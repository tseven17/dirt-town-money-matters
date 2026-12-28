// Where jobs, pay and players meet. One of these runs in every game: the host's decides; a guest's asks, holds back what it does not
// know yet and shows the copy it was sent. No game, Steam or Windows in here: tests/desk_tests.inc runs a host and its guests with it.
#pragma once
#include "jobs.h"
#include <memory>

namespace mm {
struct News { char kind = 0; std::string text; int job = 0; double money = 0; };       // d a job of this player's is done, f it ended otherwise, t a line to tell
class Desk {
public:
    Book book;                                           // the host's: the save's. A guest's: what the host sent
    JobRule rule;                                        // what holds here. outside is 100 where a sale is paid to the whole crew
    bool on = false;                                     // jobs run in this game. false: every sale is paid in full
    bool guest = false, real = true;                     // real: a game, not the editor's test drive
    std::string me, name;
    int tick = 0;                                        // this game's

    // a game begins or ends
    void begin_host(const std::string& uid, const std::string& new_game, int loaded_tick, long long now = 0);       // new_game: a name for its sums, if it has none
    void begin_guest();
    void known_as(const std::string& id);                // this player's id, which can come late
    void end();                                          // what a guest was not told about is paid: now, or with the next start
    bool heard() const { return !guest || heard_; }

    // ---- sales. What it cannot judge is paid in full
    double keep(long long now) const;                    // this player's own sale, about to be booked by the game: which part of it to pay at once, 0 to 1
    double own_sale(const Delivery&, double paid, bool cut, long long now);  // it is booked. cut: the game paid what keep said, `paid`. Gives what is to be paid on top now
    double part_of_truck(const Delivery&, long long now);                    // on the host: what a player's part of a truck pays
    double nobodys(double money, const std::string& id) const;               // on the host: what of a truck's unnamed ore pays this player
    void peer_sale(const Delivery&, const Ores* prices = nullptr);           // on the host: a guest's, as the game tells it: without its ores. prices: a tonne's, now
    void fed(const std::string& id, const Ores&, int tick);                  // into the load-out's hopper

    // ---- time and talk
    void pass(int tick, long long now, const std::map<std::string, std::string>& here, const Store&, const Board*);       // here: id, name of everyone in the game
    std::string say(const std::set<std::string>& here) const;                // goes along with every message
    void hear_guest(const std::string& text, const std::string& from, const std::string& name, long long now, const Ores& prices);
    void hear_host(const std::string& text, long long now);                  // a whole message, not a cheer
    void ask(Ask, long long now);                        // this player's
    bool waiting() const { return !asks_.empty(); }
    bool account(bool saved);                            // the game has written this player's account, or a game begins with it as it was written last. True: changed
    double due(bool until_saved = false);                // what jobs still owe this player; it counts as paid then. until_saved: PayTaken
    void rename(const std::string& from, const std::string& to);
    std::set<std::string> knowing() const;               // on the host: whose mod knows of jobs

    std::vector<News> news;                              // to be shown, and taken out
    bool dirty = false;                                  // for the file
    unsigned version = 0;                                // goes up with news for the others

    // ---- the file: every save's book, and what a guest still has coming
    std::map<std::string, Book> kept;
    PayTaken taken;                                      // how far this player was paid: in the same file as what it is paid from, so that one cannot be there without the other
    std::string write() const;
    bool read(const std::string&);
    void forget(const std::string& uid) { if (uid != book.uid && kept.erase(uid)) dirty = true; }
    Person total(int* level = nullptr, int* firm_level = nullptr) const;     // this player over all saves, for the badges
private:
    struct Own { long long n = 0, at = 0; std::string game; Delivery s; double held = 0, ahead = 0; };        // ahead: paid without word from the host
    std::vector<Own> own_;                               // as a guest: sales the host has not judged yet
    struct Peer { Delivery s; std::shared_ptr<const Ores> prices; };         // the prices it was sold at
    std::vector<Peer> peers_;                            // on the host: guests' sales whose own word has not come yet
    std::map<std::pair<std::string, long long>, int> lost_;                  // sales a guest tells of that this game has not seen: since when
    int least_ = 100, least_at_ = 0;                     // the smallest percent of the last minute: a guest can have sold before word of another came
    std::map<std::string, std::vector<long long>> asked_;                    // which numbers a guest wants to hear about
    std::vector<Ask> asks_;
    std::map<std::string, std::pair<long long, int>> answered_;
    double ahead_ = 0, ahead_had_ = 0;                   // paid without word from a host, all in all; as it was in the file
    long long last_id_ = 0, heard_at_ = 0;
    bool heard_ = false, first_ = true, explained_ = false;
    std::set<int> seen_;                                 // jobs whose end was shown
    std::map<int, int> running_;                         // jobs that were running at the last look, and their round
    long long number(long long now) { return last_id_ = std::max(last_id_ + 1, now * 1000); }
    double owed(const Book&) const;                      // of this player's bonuses there: not paid, or lost with the account
    void change() { dirty = true; version++; }
    bool mine(const Task&) const;
    void look();                                         // what is new for this player
    void tell_sale(double money, double job, double paid);
    std::vector<const Book*> worth_keeping() const;      // newest first
    void go_ahead(Own&);
    void answer(const Ask&, int);
};
}  // namespace mm
