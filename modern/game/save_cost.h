// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A load can precede the first frame. Keep stream counters separate from the
// per-frame histogram and never start or finish a game frame for a file event.
namespace FrameCost {
long long Now();
enum class FileStage {
    Prepare, CreateStorage, Metadata, LinkStream, Serialize, Unlink, Commit, Release, Publish, Compress, Write,
    Preflight, PreflightRead, PreflightDecode, Restore, Read, Decode, Fixups, Activate, Count
};
struct FileSample {
    long long ticks[static_cast<unsigned>(FileStage::Count)]{};
    long long elapsed{};
    unsigned batch{}, frame{}, writes{}, fullBlocks{}, multiWrites{}, multiBlocks{}, maxBlocks{}, compressed{}, checked{}, decoded{};
    bool inFrame{}, load{}, success{}, replay{};

    void CountWrite(unsigned blocks) {
        if (replay) return;
        ++writes;
        fullBlocks += blocks;
        if (blocks > 1) {
            ++multiWrites;
            multiBlocks += blocks;
        }
        if (blocks > maxBlocks) maxBlocks = blocks;
    }
};
inline thread_local FileSample* fileSample = nullptr;
void RecordFile(const FileSample& sample);
struct FileOperation {
    FileSample sample;
    long long start{};
    explicit FileOperation(bool load);
    ~FileOperation();
    FileOperation(const FileOperation&) = delete;
    FileOperation& operator=(const FileOperation&) = delete;
};
struct FileTimer {
    FileStage stage;
    long long start;
    explicit FileTimer(FileStage s) : stage(s), start(fileSample ? Now() : 0) {}
    void Next(FileStage next) {
        if (!start) return;
        const auto end = Now();
        fileSample->ticks[static_cast<unsigned>(stage)] += end - start;
        start = end;
        stage = next;
    }
    void Stop() {
        if (start) {
            fileSample->ticks[static_cast<unsigned>(stage)] += Now() - start;
            start = 0;
        }
    }
    ~FileTimer() { Stop(); }
};
}
