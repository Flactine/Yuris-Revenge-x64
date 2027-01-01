// SPDX-License-Identifier: GPL-3.0-or-later
#include "ogg_stream.h"

#include <climits>
#include <cstring>
#include <new>

#include "wwfile.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/mathematics.h>
#include <libavutil/mem.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
}

#ifndef YR_FFMPEG_STATIC
#include "../ffmpeg_runtime.h"
#define YR_SWRESAMPLE YR_CODEC_NAME("swresample",LIBSWRESAMPLE_VERSION_MAJOR)
#endif

namespace {

constexpr int IoBufferSize = 4096;

} // namespace

struct AudioOggStream {
	AVIOContext * io = nullptr;
	AVFormatContext * format = nullptr;
	AVCodecContext * codec = nullptr;
	AVPacket * packet = nullptr;
	AVFrame * frame = nullptr;
	SwrContext * resample = nullptr;
	int stream_index = -1;
	int rate = 0;
	int channels = 0;
	unsigned char * pending = nullptr;
	int pending_capacity = 0;
	int pending_bytes = 0;
	int pending_pos = 0;
	bool draining = false;
	bool finished = false;
	bool failed = false;
};

namespace {

int ReadCallback(void * opaque, uint8_t * buffer, int size)
{
	if (size <= 0) return 0;
	const int got = static_cast<FileClass *>(opaque)->Read(buffer, size);
	if (got < 0) return AVERROR(EIO);
	if (!got) return AVERROR_EOF;
	return got;
}

int64_t SeekCallback(void * opaque, int64_t offset, int whence)
{
	FileClass * file = static_cast<FileClass *>(opaque);
	if (whence & AVSEEK_SIZE) return file->Size();
	whence &= ~AVSEEK_FORCE;
	if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END) return AVERROR(EINVAL);
	if (offset < INT_MIN || offset > INT_MAX) return AVERROR(EINVAL);
	const int pos = file->Seek(static_cast<int>(offset), whence);
	return pos < 0 ? AVERROR(EIO) : pos;
}

// Convert the decoded frame to interleaved S16 and keep the remainder for the next read.
bool EnqueueFrame(AudioOggStream * stream, SwrContext * resample, AVFrame * frame, int channels)
{
	if (frame->ch_layout.nb_channels != channels || frame->sample_rate != stream->rate ||
		frame->format != stream->codec->sample_fmt) return false;
	const int samples = swr_get_out_samples(resample, frame->nb_samples);
	if (samples <= 0 || samples > INT_MAX / (channels * 2)) return false;
	const int need = samples * channels * 2;
	if (need > stream->pending_capacity) {
		void * grown = av_realloc(stream->pending, static_cast<size_t>(need));
		if (!grown) return false;
		stream->pending = static_cast<unsigned char *>(grown);
		stream->pending_capacity = need;
	}
	unsigned char * output = stream->pending;
	const int got = swr_convert(resample, &output, samples,
		const_cast<const uint8_t **>(frame->extended_data), frame->nb_samples);
	av_frame_unref(frame);
	if (got < 0) return false;
	stream->pending_pos = 0;
	stream->pending_bytes = got * channels * 2;
	return true;
}

void Release(AudioOggStream * stream)
{
	if (!stream) return;
	if (stream->resample) swr_free(&stream->resample);
	if (stream->frame) av_frame_free(&stream->frame);
	if (stream->packet) av_packet_free(&stream->packet);
	if (stream->codec) avcodec_free_context(&stream->codec);
	if (stream->format) avformat_close_input(&stream->format);
	if (stream->io) {
		av_freep(&stream->io->buffer);
		avio_context_free(&stream->io);
	}
	av_free(stream->pending);
	delete stream;
}

AudioOggStream * Fail(AudioOggStream * stream)
{
	Release(stream);
	return nullptr;
}

} // namespace

bool AudioOggAvailable() noexcept
{
#ifdef YR_FFMPEG_STATIC
	return true;
#else
	static const bool ready=YR::Media::CommonCodecs() && YR::Media::ResolveImports(YR_SWRESAMPLE);
	return ready;
#endif
}

AudioOggStream * AudioOggOpen(FileClass * file, int * rate, int * channels, long long * frames)
{
	if (!file || !rate || !channels || !frames || !file->Is_Open()) return nullptr;
	if (!AudioOggAvailable() || file->Seek(0, SEEK_SET) != 0) return nullptr;

	AudioOggStream * stream = new (std::nothrow) AudioOggStream();
	if (!stream) return nullptr;

	unsigned char * io_buffer = static_cast<unsigned char *>(av_malloc(IoBufferSize));
	if (!io_buffer) return Fail(stream);
	stream->io = avio_alloc_context(io_buffer, IoBufferSize, 0, file, ReadCallback, nullptr, SeekCallback);
	if (!stream->io) {
		av_free(io_buffer);
		return Fail(stream);
	}

	stream->format = avformat_alloc_context();
	if (!stream->format) return Fail(stream);
	stream->format->pb = stream->io;
	stream->format->flags |= AVFMT_FLAG_CUSTOM_IO;
	const AVInputFormat * ogg = av_find_input_format("ogg");
	if (!ogg || avformat_open_input(&stream->format, nullptr, ogg, nullptr) < 0) return Fail(stream);
	if (avformat_find_stream_info(stream->format, nullptr) < 0) return Fail(stream);

	const AVCodec * decoder = nullptr;
	const int index = av_find_best_stream(stream->format, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0);
	if (index < 0 || !decoder) return Fail(stream);
	AVStream * audio = stream->format->streams[index];
	if (audio->codecpar->codec_id != AV_CODEC_ID_VORBIS || !audio->codecpar->ch_layout.nb_channels) return Fail(stream);

	const int sample_rate = audio->codecpar->sample_rate;
	const int channel_count = audio->codecpar->ch_layout.nb_channels;
	if (sample_rate <= 0 || sample_rate > INT_MAX / 4 || (channel_count != 1 && channel_count != 2)) return Fail(stream);

	int64_t duration = audio->duration;
	if (duration == AV_NOPTS_VALUE || duration <= 0) {
		if (stream->format->duration == AV_NOPTS_VALUE || stream->format->duration <= 0) return Fail(stream);
		duration = av_rescale_q(stream->format->duration, AV_TIME_BASE_Q, audio->time_base);
	}
	const int64_t frame_count = av_rescale_q(duration, audio->time_base, AVRational{1, sample_rate});
	// The playback API uses signed byte counts. Reject unplayable overrides
	// here so theme discovery can still select the original WAV.
	if (frame_count <= 0 || frame_count > (INT_MAX - 3) / (channel_count * 2)) return Fail(stream);

	stream->codec = avcodec_alloc_context3(decoder);
	if (!stream->codec) return Fail(stream);
	if (avcodec_parameters_to_context(stream->codec, audio->codecpar) < 0) return Fail(stream);
	stream->codec->pkt_timebase = audio->time_base;
	if (avcodec_open2(stream->codec, decoder, nullptr) < 0) return Fail(stream);

	AVChannelLayout output_layout{};
	av_channel_layout_default(&output_layout, channel_count);
	const int layout_result = swr_alloc_set_opts2(&stream->resample, &output_layout, AV_SAMPLE_FMT_S16,
		sample_rate, &stream->codec->ch_layout, stream->codec->sample_fmt, sample_rate, 0, nullptr);
	av_channel_layout_uninit(&output_layout);
	if (layout_result < 0 || !stream->resample || swr_init(stream->resample) < 0) return Fail(stream);

	stream->packet = av_packet_alloc();
	stream->frame = av_frame_alloc();
	if (!stream->packet || !stream->frame) return Fail(stream);

	stream->stream_index = index;
	stream->rate = sample_rate;
	stream->channels = channel_count;
	*rate = sample_rate;
	*channels = channel_count;
	*frames = frame_count;
	return stream;
}

int AudioOggRead(AudioOggStream * stream, void * pcm, int bytes)
{
	if (!stream || !pcm || bytes < 0) return -1;
	unsigned char * output = static_cast<unsigned char *>(pcm);
	int produced = 0;

	while (produced < bytes) {
		if (stream->pending_pos < stream->pending_bytes) {
			int count = stream->pending_bytes - stream->pending_pos;
			if (count > bytes - produced) count = bytes - produced;
			memcpy(output + produced, stream->pending + stream->pending_pos, count);
			stream->pending_pos += count;
			produced += count;
			continue;
		}
		if (stream->failed || stream->finished) break;

		const int received = avcodec_receive_frame(stream->codec, stream->frame);
		if (received == 0) {
			if (!EnqueueFrame(stream, stream->resample, stream->frame, stream->channels)) {
				stream->failed = true;
				break;
			}
			continue;
		}
		if (received == AVERROR_EOF) {
			stream->finished = true;
			break;
		}
		if (received != AVERROR(EAGAIN)) {
			stream->failed = true;
			break;
		}
		if (stream->draining) {
			stream->finished = true;
			break;
		}

		bool sent = false;
		while (!sent) {
			const int read = av_read_frame(stream->format, stream->packet);
			if (read == AVERROR_EOF) {
				stream->draining = true;
				if (avcodec_send_packet(stream->codec, nullptr) < 0) stream->failed = true;
				sent = true;
			} else if (read < 0) {
				stream->failed = true;
				sent = true;
			} else if (stream->packet->stream_index != stream->stream_index) {
				av_packet_unref(stream->packet);
			} else {
				const int sent_packet = avcodec_send_packet(stream->codec, stream->packet);
				av_packet_unref(stream->packet);
				if (sent_packet < 0 && sent_packet != AVERROR(EAGAIN)) stream->failed = true;
				sent = true;
			}
		}
	}
	return stream->failed && !produced ? -1 : produced;
}

void AudioOggClose(AudioOggStream * stream)
{
	Release(stream);
}
