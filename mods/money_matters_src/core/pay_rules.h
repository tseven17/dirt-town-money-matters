// Who gets the money for a delivery. No game or Windows code in here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace mm {
// The host says what each player has earned from load-out trucks, or jobs, since its game began: a sum, not a payment, so a message
// that comes twice or not at all changes nothing. Each guest pays itself what is new.
// A sum can go back when the host's file does (a crash, a full disk, a copy put back). So each start of the host's game is a run with a
// higher number, and says with which sums it began: a guest who was paid further than that goes on from there. Within a run
// a lower sum is an old message, and so is anything from a lower run.
struct PayList {
    std::string game;                                    // "": nothing said
    bool on = false;                                     // a guest's: its game holds back its share now
    std::map<std::string, double> sums, joined;          // joined: the sum when that player came in
    long long run = 0;                                   // about when it began, in seconds; 0 a version that does not say
    std::map<std::string, double> from;                  // the sums it began with
    void begin(long long now) { run = std::max(run + 1, now); from = sums; joined.clear(); }
    void meet(const std::string& id) { const auto s = sums.find(id); joined.try_emplace(id, s == sums.end() ? 0 : s->second); from.try_emplace(id, 0.0); }
    void rename(const std::string& was, const std::string& id) {      // what the old name had is still to be paid to the new one
        if (was == id) return;
        if (joined.erase(was)) meet(id);
        for (auto* m : {&sums, &from}) if (const auto it = m->find(was); it != m->end()) { const double v = it->second; m->erase(it); (*m)[id] += v; }
    }
};
struct PayTaken {
    std::map<std::string, double> sums;                  // by the host's game and this player: how far it was paid. Kept in the file
    std::map<std::string, double> unsaved;               // the game writes the account down later. Until then: how far the account as it was written last was paid
    std::map<std::string, long long> runs;               // by the same: the run it was paid in last
    bool saved() { const bool any = !unsaved.empty(); unsaved.clear(); return any; }        // the game has written the account
    bool lost() {                                        // a game starts with the account as it was written last
        for (auto& [key, before] : unsaved) sums[key] = before;
        return saved();
    }
    double due(const PayList& l, const std::string& me, bool until_saved = false) {
        double now = 0;
        double* had = open(l, me, now);
        const double d = had ? now - *had : 0;
        if (d <= 0.005) return 0;
        if (until_saved) unsaved.try_emplace(l.game + " " + me, *had);
        *had = now;
        return d;
    }
    // some of that sum was paid another way already. false: not known yet how far it was paid, so ask again
    bool credit(const PayList& l, const std::string& me, double m) {
        double now = 0;
        double* had = open(l, me, now);
        if (!had) return false;
        move(l.game + " " + me, m);
        return true;
    }
private:
    void move(const std::string& key, double by) { sums[key] += by; if (const auto u = unsaved.find(key); u != unsaved.end()) u->second += by; }      // what a crash gives back stays the same
    double* open(const PayList& l, const std::string& me, double& now) {      // how far that sum was paid. null: not to be paid by this message
        if (l.game.empty() || me.empty()) return nullptr;
        const auto it = l.sums.find(me), from = l.from.find(me), came = l.joined.find(me);
        auto sound = [](double v) { return std::isfinite(v) && v >= 0 && v <= 1e12; };
        now = it == l.sums.end() ? 0 : it->second;
        if (!sound(now)) return nullptr;
        const bool told = it == l.sums.end() || (from != l.from.end() && sound(from->second));
        const std::string key = l.game + " " + me;
        const auto had = sums.find(key);
        if (had == sums.end()) {                         // the first time in that game: what came before this player is not theirs to take
            if (l.run && !told) return nullptr;
            while (sums.size() >= 500) {                 // the one that was not played for longest
                auto old = sums.end();
                for (auto s = sums.begin(); s != sums.end(); ++s) if (!s->first.starts_with("ahead ") && (old == sums.end() || runs[s->first] < runs[old->first])) old = s;
                if (old == sums.end()) break;
                unsaved.erase(old->first); runs.erase(old->first); sums.erase(old);
            }
            if (l.run) runs[key] = l.run;
            return &(sums[key] = came != l.joined.end() && sound(came->second) ? std::min(came->second, now) : now);
        }
        if (l.run) {
            const auto r = runs.find(key);
            const long long was = r == runs.end() ? 0 : r->second;
            if (l.run < was) return nullptr;             // from before the host's game started again
            if (l.run > was) {
                if (was && !told) return nullptr;
                const double base = !was ? now : it == l.sums.end() ? 0 : std::min(from->second, now);
                if (had->second > base) move(key, base - had->second);
                runs[key] = l.run;
            }
        }
        return &had->second;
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
