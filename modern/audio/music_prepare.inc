// SPDX-License-Identifier: GPL-3.0-or-later
// Included by audplay.cpp next to the private streamer and channel helpers.
namespace YR::Music {
namespace {
using MusicClock = std::chrono::steady_clock;
std::uint64_t Elapsed(MusicClock::time_point since)
{
    return std::chrono::duration_cast<std::chrono::microseconds>(MusicClock::now() - since).count();
}

struct Request {
    Snapshot source;
    TimeStamp buffering{}, frame{}, prime{};
    std::uint64_t serial{};
};

struct Prepared {
    AudioStreamer input{};
    bool legacy{};
    bool ready{};

    void CloseFile()
    {
#if defined(YR_AUDIO_OGG)
        if (input.ogg) AudioOggClose(std::exchange(input.ogg, nullptr));
#endif
        delete std::exchange(input.file, nullptr);
    }

    ~Prepared()
    {
        if (input.in) STM_AccessRelease(input.in);
        if (input.out) STM_AccessRelease(input.out);
        if (input.stream) STM_StreamDestroy(input.stream);
        CloseFile();
    }

    void Prime(const Request& request)
    {
        bool ogg = false;
        input.file = Open(*request.source, ogg).release();
        if (!input.file) {
            // The mount changed, so resolve the name again on the game thread.
            legacy = true;
            return;
        }
        AudioFormatInit(&input.format);
        if (!readStreamFormat(&input, ogg)) return;
        const int capacity = AudioFormatBytes(&input.format, request.buffering);
        if (capacity <= 0 || capacity > 64 * 1024 * 1024) return;
        input.frame_size = AudioFormatBytes(&input.format, request.frame * 2);
        input.stream = STM_StreamCreate();
        if (!input.stream || !input.frame_size ||
            !recalcBuffering(&input, request.buffering, &input.format)) {
            // Under memory pressure the existing live ring may still fit.
            legacy = true;
            return;
        }
        STM_StreamReset(input.stream);
        input.in = STM_StreamAcquireAccess(input.stream, 0);
        input.out = STM_StreamAcquireAccess(input.stream, 1);
        if (!input.in || !input.out) { legacy = true; return; }
        ready = streamFill(&input, request.prime) > 0;
    }

    void Exchange(AudioStreamer& live)
    {
        // The channel, callbacks, player volume and pause/lock objects stay put.
        std::swap(live.stream, input.stream);
        std::swap(live.in, input.in);
        std::swap(live.out, input.out);
        std::swap(live.file, input.file);
#if defined(YR_AUDIO_OGG)
        std::swap(live.ogg, input.ogg);
#endif
        std::swap(live.format, input.format);
        std::swap(live.total_bytes, input.total_bytes);
        std::swap(live.bytes_left, input.bytes_left);
        std::swap(live.data_start, input.data_start);
        std::swap(live.frame_size, input.frame_size);
    }
};

// One job in flight, one replaceable request and one result. Source, ring
// allocation, I/O, decode and disposal all happen outside the handoff mutex.
class Preparer {
    std::mutex mutex;
    std::condition_variable changed;
    std::thread worker;
    Request pending;
    std::unique_ptr<Prepared> result, retired;
    std::uint64_t serial{}, workerUs{};
    bool done{}, quitting{};

    // Only the game thread reads or updates these fields.
    AudioStreamer* owner{};
    int selected = -1;
    TimeStamp retryAt{};
    PlaybackStats stats;

    void Run()
    {
        for (;;) {
            Request job;
            std::unique_ptr<Prepared> old;
            {
                std::unique_lock lock(mutex);
                changed.wait(lock, [&] { return quitting || pending.source || retired; });
                if (quitting) return;
                job = std::move(pending);
                old = std::move(retired);
            }
            old.reset();
            if (!job.source) continue;
            const auto start = MusicClock::now();
            std::unique_ptr<Prepared> next;
            try {
                next = std::make_unique<Prepared>();
                next->Prime(job);
            } catch (...) {
                next.reset();
            }
            {
                std::lock_guard lock(mutex);
                if (quitting || job.serial != serial) continue;
                result = std::move(next);
                workerUs = Elapsed(start);
                done = true;
            }
        }
    }

    State Queue(AudioStreamer* stream, int index)
    {
        auto source = GetSource(index);
        if (!source) return State::Legacy;
        const auto start = MusicClock::now();
        if (!worker.joinable()) {
            try { worker = std::thread([this] { Run(); }); }
            catch (...) { return State::Legacy; }
        }
        const TimeStamp prime = (std::max)((std::max)(stream->channel->bufferTime * 2,
            TimeStamp(thread.interval * 4)), TimeStamp(SECONDS(4)));
        {
            std::lock_guard lock(mutex);
            pending = {std::move(source), stream->buffering, stream->channel->frameTime, prime, ++serial};
        }
        owner = stream;
        selected = index;
        retryAt = 0;
        changed.notify_one();
        ++stats.queued;
        stats.maxQueueUs = (std::max)(stats.maxQueueUs, Elapsed(start));
        return State::Preparing;
    }

public:
    ~Preparer() { Stop(); }

    bool Invalidate(AudioStreamer* stream)
    {
        if (!owner || (stream && owner != stream)) return false;
        {
            std::lock_guard lock(mutex);
            ++serial;
            pending = {};
            done = false;
            if (result) retired = std::move(result);
        }
        owner = nullptr;
        ++stats.discarded;
        changed.notify_one();
        return true;
    }

    State Poll(AudioStreamer* stream, int index)
    {
        if (owner && (owner != stream || selected != index)) Invalidate(nullptr);
        if (!stream || !stream->channel) return State::Legacy;
        if (Locked(&stream->lock) || Locked(&stream->pause) ||
            (stream->flags & (AS_PLAYING | AS_PAUSED))) return State::Preparing;
        if (!owner) return Queue(stream, index);
        if (retryAt && AudioGetTime() < retryAt) return State::Preparing;

        std::unique_ptr<Prepared> next;
        {
            std::unique_lock lock(mutex, std::try_to_lock);
            if (!lock || !done) return State::Preparing;
            // The normal refill thread may be reading another stream. Defer
            // publication by one service tick instead of waiting behind it.
            if (!TryEnterCriticalSection(&streamLock)) {
                ++stats.busy;
                return State::Preparing;
            }
            next = std::move(result);
            done = false;
            stats.maxPrepareUs = (std::max)(stats.maxPrepareUs, workerUs);
        }
        const auto start = MusicClock::now();
        State state = State::Failed;
        bool legacyFile = false;
        if (!next || next->legacy) {
            state = State::Legacy;
        } else if (next->ready) {
            AudioChannelStop(stream->channel);
            legacyFile = !stream->privateMusicFile;
            next->Exchange(*stream);
            stream->privateMusicFile = true;
            if (startBufferedStream(stream)) {
                state = State::Started;
                ++stats.started;
            } else {
                AudioChannelStop(stream->channel);
                next->Exchange(*stream);
                stream->privateMusicFile = !legacyFile;
                legacyFile = false;
                // A driver that cannot start a stopped channel has consumed
                // no samples. Keep this prime and throttle retries until the
                // device recovers, or another request supersedes this song.
                state = State::Preparing;
                retryAt = AudioGetTime() + SECONDS(1);
                ++stats.retries;
            }
        }
        LeaveCriticalSection(&streamLock);
        if (state != State::Preparing) owner = nullptr;
        if (state == State::Failed) ++stats.failed;
        // A legacy CCFileClass must be destroyed by its original thread.
        if (legacyFile) next->CloseFile();
        if (next) {
            std::lock_guard lock(mutex);
            if (state == State::Preparing) {
                result = std::move(next);
                done = true;
            } else {
                retired = std::move(next);
                changed.notify_one();
            }
        }
        stats.maxPublishUs = (std::max)(stats.maxPublishUs, Elapsed(start));
        return state;
    }

    void Stop()
    {
        if (!worker.joinable()) return;
        Invalidate(nullptr);
        {
            std::lock_guard lock(mutex);
            quitting = true;
        }
        changed.notify_one();
        worker.join();
        retired.reset();
        quitting = false;
    }

    void Report()
    {
        ReportPlayback(stats);
        stats = {};
    }
};

Preparer music;
}

State Advance(AudioStreamer* stream, int index) { return music.Poll(stream, index); }
bool Cancel(AudioStreamer* stream) { return music.Invalidate(stream); }
void Shutdown()
{
    music.Stop();
    music.Report();
}

bool TryStopFaded(AudioStreamer* stream)
{
    if (!(stream->flags & AS_PLAYING)) return !(stream->flags & AS_PAUSED);
    if (Locked(&stream->lock) || !TryEnterCriticalSection(&streamLock)) return false;
    AudioChannelStop(stream->channel);
    LeaveCriticalSection(&streamLock);
    return true;
}
}
