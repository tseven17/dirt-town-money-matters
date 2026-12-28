// The game writes its autosave in a thread of its own. The board goes with a save only once that one is whole.
#pragma once
#include <string>
#include <utility>

namespace mm {
class SaveWatch {
public:
    void begun(const std::string& path) { path_ = path; }
    std::string ended(bool whole) { std::string p = std::exchange(path_, {}); return whole ? p : ""; }          // where it is now, "" when it failed
    void forget() { path_.clear(); }
private:
    std::string path_;
};
}  // namespace mm
