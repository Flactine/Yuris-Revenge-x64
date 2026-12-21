// SPDX-License-Identifier: GPL-3.0-or-later
// Checks the Ogg Vorbis stream decoder against the generated fixture.
#include "audio/ogg_stream.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "wwfile.h"

namespace {

class MemoryFile final : public FileClass
{
public:
	explicit MemoryFile(std::vector<unsigned char> const & bytes) : data(bytes) {}
	char const * File_Name(void) const override { return "ogg-check"; }
	char const * Set_Name(char const *) override { return File_Name(); }
	int Create(void) override { return 0; }
	int Delete(void) override { return 0; }
	bool Is_Available(int) override { return !data.empty(); }
	bool Is_Open(void) const override { return open; }
	int Open(char const *, int rights) override { return Open(rights); }
	int Open(int rights) override
	{
		open = (rights & READ) != 0;
		position = 0;
		return open ? 1 : 0;
	}
	int Read(void * buffer, int size) override
	{
		if (!open || size <= 0) return 0;
		int left = static_cast<int>(data.size()) - position;
		if (left > size) left = size;
		if (left > 0) std::memcpy(buffer, data.data() + position, left);
		position += left;
		return left;
	}
	int Seek(int offset, int direction) override
	{
		if (!open) return -1;
		long long target = offset;
		if (direction == SEEK_CUR) target += position;
		if (direction == SEEK_END) target += static_cast<long long>(data.size());
		if (target < 0 || target > static_cast<long long>(data.size())) return -1;
		position = static_cast<int>(target);
		return position;
	}
	int Size(void) override { return static_cast<int>(data.size()); }
	int Write(void const *, int) override { return 0; }
	void Close(void) override { open = false; }
	void Error(int, int, char const *) override {}

private:
	std::vector<unsigned char> data;
	int position = 0;
	bool open = false;
};

void Check(bool condition, char const * message)
{
	if (condition) return;
	std::fprintf(stderr, "FAIL %s\n", message);
	std::exit(1);
}

std::vector<unsigned char> Load(char const * path)
{
	std::FILE * file = nullptr;
	Check(fopen_s(&file, path, "rb") == 0 && file, "open fixture");
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	Check(size > 0, "fixture size");
	std::vector<unsigned char> data(static_cast<std::size_t>(size));
	Check(std::fread(data.data(), 1, data.size(), file) == data.size(), "read fixture");
	std::fclose(file);
	return data;
}

std::vector<unsigned char> Decode(std::vector<unsigned char> const & data, int chunk,
	int & rate, int & channels, long long & frames)
{
	MemoryFile file(data);
	Check(file.Open(FileClass::READ) != 0, "open memory file");
	AudioOggStream * stream = AudioOggOpen(&file, &rate, &channels, &frames);
	Check(stream != nullptr, "open decoder");
	std::vector<unsigned char> pcm;
	std::vector<unsigned char> block(static_cast<std::size_t>(chunk));
	for (;;) {
		const int got = AudioOggRead(stream, block.data(), chunk);
		Check(got >= 0 && got <= chunk, "read status");
		if (!got) break;
		pcm.insert(pcm.end(), block.begin(), block.begin() + got);
		if (pcm.size() > 64 * 1024 * 1024) Check(false, "decoded size");
	}
	AudioOggClose(stream);
	return pcm;
}

} // namespace

int main(int argc, char ** argv)
{
	if (argc==2 && !std::strcmp(argv[1],"--missing-runtime")) {
		const std::vector<unsigned char> bytes(32);
		MemoryFile file(bytes);
		int rate=0, channels=0;
		long long frames=0;
		Check(file.Open(FileClass::READ) && !AudioOggOpen(&file,&rate,&channels,&frames) &&
			!file.Seek(0,SEEK_CUR), "missing runtime leaves input untouched");
		return 0;
	}
	Check(argc == 2, "fixture path argument");
	const std::vector<unsigned char> data = Load(argv[1]);
	int rate = 0;
	int channels = 0;
	long long frames = 0;

	const std::vector<unsigned char> whole = Decode(data, 1 << 20, rate, channels, frames);
	Check(rate == 22050 && channels == 1 && frames == 22050, "fixture stream information");
	Check(whole.size() == static_cast<std::size_t>(frames) * channels * 2, "decoded frame count");
	short peak = 0;
	for (std::size_t i = 0; i + 1 < whole.size(); i += 2) {
		short sample;
		std::memcpy(&sample, whole.data() + i, 2);
		if (sample < 0) sample = static_cast<short>(-sample);
		if (sample > peak) peak = sample;
	}
	Check(peak > 1000, "decoded audio is not silent");
	unsigned long long hash = 0xcbf29ce484222325ULL;
	for (unsigned char byte : whole) {
		hash ^= byte;
		hash *= 0x100000001b3ULL;
	}
	Check(hash == 0xf3d347510f3adcbfULL, "decoded samples match the reference PCM");

	const std::vector<unsigned char> chunks = Decode(data, 7, rate, channels, frames);
	Check(chunks == whole, "small reads match one large read");

	{
		MemoryFile file(data);
		Check(file.Open(FileClass::READ) != 0, "open memory file for repeated close");
	}
	std::vector<unsigned char> garbage(64, 0xA5);
	{
		MemoryFile file(garbage);
		Check(file.Open(FileClass::READ) != 0, "open garbage file");
		int r = 0, c = 0;
		long long f = 0;
		Check(AudioOggOpen(&file, &r, &c, &f) == nullptr, "garbage is not an Ogg stream");
	}
	std::puts("Ogg stream checks passed.");
	return 0;
}
