// Writes the mod's own files beside the game: no step of the game waits for the disk, or for the text of a long history. A thread of
// Windows' own pool does it, and only while there is something to write.
#pragma once
#include "read_file.h"
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>

namespace mm {
class FileWriter {
public:
    using Text = std::function<std::string()>;           // makes the text. It runs beside the game: only what it holds itself, nothing of the game's or the mod's
    void put(const std::wstring& path, Text text) {      // of one file only the newest is written
        {
            std::lock_guard<std::mutex> l(lock_);
            next_[path] = std::move(text);
            if (busy_) return;
            busy_ = true;
        }
        if (!TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void* me) { ((FileWriter*)me)->work(); }, this, nullptr)) work();
    }
    bool done(int most_ms = 0) {                         // all of it is on the disk, or could not be written. Waits that long for it
        std::unique_lock<std::mutex> l(lock_);
        return idle_.wait_for(l, std::chrono::milliseconds(most_ms), [&] { return !busy_; });
    }
    DWORD failed(const std::wstring& path) {             // the error of its last try, once; 0 none
        std::lock_guard<std::mutex> l(lock_);
        const auto f = failed_.find(path);
        if (f == failed_.end()) return 0;
        const DWORD error = f->second;
        failed_.erase(f);
        return error;
    }
private:
    void work() {
        for (;;) {
            std::pair<std::wstring, Text> job;
            {
                std::lock_guard<std::mutex> l(lock_);
                if (next_.empty()) { busy_ = false; idle_.notify_all(); return; }
                job = {next_.begin()->first, std::move(next_.begin()->second)};
                next_.erase(next_.begin());
            }
            DWORD error = 0;
            try {
                const std::string text = job.second();
                for (int tries = 50; !try_to_write(job.first, text); Sleep(20))        // held for a moment by a virus scanner or a backup
                    if (!--tries) { error = GetLastError(); if (!error) error = ERROR_WRITE_FAULT; break; }
            } catch (...) { error = ERROR_NOT_ENOUGH_MEMORY; }
            std::lock_guard<std::mutex> l(lock_);
            if (error) failed_[job.first] = error; else failed_.erase(job.first);
        }
    }
    std::mutex lock_;
    std::condition_variable idle_;
    std::map<std::wstring, Text> next_;
    std::map<std::wstring, DWORD> failed_;
    bool busy_ = false;
};
}  // namespace mm
