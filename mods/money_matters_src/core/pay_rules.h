// Who gets the money for a delivery. No game or Windows code in here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>

namespace mm {
// The host says what each player has earned from load-out trucks since its game began: a sum, not a payment, so a message
// that comes twice or not at all changes nothing. Each guest pays itself what is new.
struct PayList {
    std::string game;                                    // "": nothing said
    bool on = false;                                     // a guest's: its game holds back its share now
    std::map<std::string, double> sums, joined;          // joined: the sum when that player came in
};
struct PayTaken {
    std::map<std::string, double> sums;                  // by the host's game and this player: how far it was paid. Kept in the file
    // The game writes the account down later. Until then: how far it was paid in the account's file, and that file's date
    struct Unsaved { double before; uint64_t date; };
    std::map<std::string, Unsaved> unsaved;
    void settle(uint64_t date, bool fresh) {             // fresh: a game starts with the account as it is in the file
        for (auto it = unsaved.begin(); it != unsaved.end();) {
            const bool lost = it->second.date == date;   // not written since
            if (lost && !fresh) { ++it; continue; }
            if (lost) sums[it->first] = it->second.before;
            it = unsaved.erase(it);
        }
    }
    double due(const PayList& l, const std::string& me, const uint64_t* date = nullptr) {
        if (l.game.empty() || me.empty()) return 0;
        const auto it = l.sums.find(me);
        const double now = it == l.sums.end() ? 0 : it->second;
        if (!std::isfinite(now) || now < 0 || now > 1e12) return 0;
        const std::string key = l.game + " " + me;
        auto had = sums.find(key);
        if (had == sums.end()) {                         // the first time in that game: what came before this player is not theirs to take
            if (sums.size() >= 500) { unsaved.erase(sums.begin()->first); sums.erase(sums.begin()); }
            const auto from = l.joined.find(me);
            had = sums.emplace(key, from != l.joined.end() && std::isfinite(from->second) && from->second >= 0 ? std::min(from->second, now) : now).first;
        }
        const double d = now - had->second;
        if (d <= 0.005) return 0;
        if (date) unsaved.try_emplace(key, Unsaved{had->second, *date});
        had->second = now;
        return d;
    }
};
// what the game's own code is to pay this player for a sale: as it has it; all of it; nothing (someone else's, or a truck
// that is split later); the game's way for now, put right once the host has said what holds
enum class Share { Game, All, None, Hold };
// others: the hopper holds what someone else tipped in, perhaps someone who has left
inline Share share_of(bool rule, bool own, bool truck, int crew, bool others = false) {
    if (!rule || (crew <= 1 && !(own && truck && others))) return Share::Game;
    return own && !truck ? Share::All : Share::None;
}
}  // namespace mm
