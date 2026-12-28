// Jobs and companies: what the board offers, what counts for a job, what it pays, who is in which company. No game, Steam or
// Windows in here. Everything is decided in the host's game; a guest has a copy to look at (desk.h says how it gets there).
#pragma once
#include "scores.h"
#include <functional>
#include <set>

namespace mm {
inline constexpr int kSecond = 60;                       // the game's ticks: they stand still while it is paused or closed
// the numbers are in the file and in messages: only add at the end
enum class Want { Ore, Any, Loads, Big, Clean, Mix };
enum class Grade { Relaxed, Normal, Rush };
enum class End { Running, Done, Late, Dropped, Spilled };
inline constexpr int kWants = 6, kGrades = 3, kEnds = 5;

struct JobRule { bool on = true; int outside = 50, places = 6; bool deadlines = true; bool operator==(const JobRule&) const = default; };      // the host's; outside: percent of its worth that ore outside a job pays

struct Offer {
    int n = 0;                                           // its number, and the job's when it is taken. Never used twice in a save
    Want want = Want::Any;
    Grade grade = Grade::Relaxed;
    int size = 0, level = 1, client = 0;                 // size 0 to 3; level: the reputation it takes
    bool starter = false;
    std::string ore[2];                                  // by shown name, "Quartz" takes quartz gravel too
    double need[2] = {};                                 // tonnes; Loads: how many, and the least each has to be; Big: the least tonnes
    double worth = 0;                                    // about what that sells for
    int rate = 25, ticks = 0, left = 0;                  // the bonus in percent; time for it, 0 no limit; how much longer it hangs on the board
};
struct Bit { int tick = 0; std::string id; double t[2] = {}, worth = 0; int loads = 0, round = 0; };      // what one sale brought to a job
struct Worker { std::string id, name; double t = 0, worth = 0, bonus = 0; };
struct Task {                                            // a job that was taken
    Offer o;
    std::string who;                                     // who took it; for a company: the one who did it for them
    std::string who_name, firm_name;
    int firm = 0, tick = 0, left = 0, out = 0;           // firm: the company, 0 alone; left: ticks; out: the tick its time was up
    std::vector<Bit> parts;
    std::map<std::string, int> spills;                   // how many each had when it was last looked at
    int spilled = 0, round = 0;                          // Clean: a spill starts the count again
    End end = End::Running;
    double bonus = 0;                                    // when it is done
    long long when = 0;
    std::vector<Worker> shares;                          // when it has ended
};
enum Role { kNobody = 0, kDriver = 1, kForeman = 2, kOwner = 3 };
struct Member { std::string name; int role = kDriver; };
struct Firm {
    int id = 0, colour = 0, emblem = 0;
    std::string name;
    std::map<std::string, Member> members;
    std::map<std::string, std::string> invited, asking;  // id, name
    double rep = 0, worth = 0, bonus = 0, tonnes = 0;
    int done = 0, failed = 0;
};
struct Person {
    std::string name;
    double rep = 0, worth = 0, bonus = 0, tonnes = 0;    // of finished jobs
    int done = 0, failed = 0, rush = 0, clean = 0, together = 0;
    bool knows = false;                                  // their mod said in this session that it knows of jobs: else their own game pays them in full
};
struct Lot { int tick = 0; std::string id, ore; double t = 0; };                       // ore in the load-out's hopper, and when it got there
struct Judged { long long n = 0; double job = 0, extra = 0; };                          // a guest's sale by its number: its worth for jobs; what the sum grew by for it, below 0 it was never seen
struct Drawn { int tick = 0; Lot lot; };                 // what a truck took out of it: a load of an older save puts it back
struct Cut { int tick = 0; std::string id; double money = 0; };                        // what a sale paid less than its worth
struct Book {
    std::string uid;                                     // the board's
    bool mine = true;                                    // this player's own save, else a host's
    int next = 1, clock = 0, refill = 0, next_firm = 1;  // clock: the tick it was last looked at
    std::vector<Offer> offers;
    std::vector<Task> tasks, past;                       // running; ended, newest last
    std::map<int, Firm> firms;
    std::map<std::string, Person> people;
    std::vector<Lot> lots;
    std::vector<Drawn> drawn;
    std::vector<Cut> cuts;
    PayList pay;                                         // what bonuses and jobs brought each: a sum that only grows, whatever save is loaded. pay.run says when it was last played too
    std::map<std::string, std::vector<Judged>> decided;  // guests' sales that were judged: never twice
};

// what this save's players manage, for offers that fit them
struct Market {
    std::vector<std::pair<std::string, double>> ores;    // that were really sold here, or on this map before: name, price
    double load = 10, best = 12, pace = 40, price = 150; // tonnes of a usual delivery and the biggest; tonnes an hour; money a tonne
};
Market market_of(const Store&, const Board&);

int level_of(double rep);                                // 1 to 10
double level_from(int level);                            // the reputation it starts at
int places_of(const Book&, const JobRule&);              // how many offers hang on the board
Offer make_offer(const std::string& save, int n, const Market&, int level, bool starter, const std::vector<Offer>& beside = {});
int bonus_rate(const Offer&, const JobRule&);            // percent; without deadlines everything pays as a relaxed job
bool counts_as(const std::string& material, const std::string& ore);
double progress(const Task&, int which = 0);             // tonnes, or loads
double part_done(const Task&);                           // 0 to 1
double counted_worth(const Task&);
double bonus_now(const Task&);                           // what it would pay for what has come in
std::string offer_title(const Offer&);                   // "40 t of azurite"
std::string offer_rule(const Offer&);                    // a sentence: what counts
const char* client_name(int);
const char* grade_name(Grade);
const char* end_name(End);
std::string time_text(double seconds);                   // "1 h 05 min", "12 min", "0:45"

struct Event { char kind; int job; std::string id; double money = 0; };                // t taken, d done, l late, x dropped, s spilled and ended, r a spill started it again, o other offers
// Every look: dt ticks have gone by. grace: how long to wait for guests' deliveries from before the time was up. waits: word of one is still to come
std::vector<Event> pass_time(Book&, const JobRule&, const Market&, int tick, int grace, long long now, const std::function<bool(const Task&)>& waits = {});
bool works(const Book&, const Task&, const std::string& id);                          // what this player sells can count for it
void watch_spills(Book&, const Board&, long long now, std::vector<Event>&);
void loaded(Book&, int tick);                            // another moment of the save was loaded: what was sold after it is undone and a job has the time left that it had then; what was paid stays paid
// A game begins with an account that was not written since: owed is what of this player's bonuses it does not have. A job they did alone, with ore that comes back too, is open again and its bonus taken back. Before loaded
bool reopen(Book&, const std::string& me, int tick, double owed);
void rename_id(Book&, const std::string& from, const std::string& to);

// ore into the hopper; and a sale: what of it was for jobs
void add_lot(Book&, const std::string& id, const Ores&, int tick);
struct Delivery { int tick = 0; std::string id, name; double money = 0, tonnes = 0; Ores ores; bool truck = false; };
struct Hit { int job; double t, worth; };
Ores checked(const Ores&, double money, double tonnes, const Ores* prices);           // a claim that does not add up is worth nothing: then it is just something that was sold. prices: value for one tonne
double settle(Book&, const JobRule&, const Delivery&, long long now, std::vector<Event>&, std::vector<Hit>* hits = nullptr);      // what it pays: its worth for jobs, part of the rest. Books it
double would_pay(const Book&, const JobRule&, const Delivery&);                            // the same, only asked
double cut_of(const Book&, const std::string& id);
void note_cut(Book&, const std::string& id, double money, int tick);

// what a player asks of the host's game. what: t take a job (n; firm 1: for the company), x drop one (n), c create (text, a colour, b emblem), e new looks for it (text, a, b), i invite (who),
// j ask to join (n), y yes to an invitation (n) or a request (who), w no to one, l leave, k remove (who), r role (who, a), h hand over (who), z close
struct Ask { long long id = 0; char what = 0; int n = 0, a = 0, b = 0; std::string text, who; };
enum Answer { kYes, kGone, kFull, kFirmFull, kLevel, kNoFirm, kNotYours, kHasFirm, kBadName, kNameTaken, kNoSuch, kOff, kFirms, kMembers, kHandFirst, kAlready, kAnswers };
const char* answer_text(int);
int decide(Book&, const JobRule&, const Ask&, const std::string& id, const std::string& name, int tick, long long now, std::vector<Event>&);
std::string clean_name(const std::string&);              // for a company: 3 to 24 letters or signs, "" when it is none
Firm* firm_of(Book&, const std::string& id);
const Firm* firm_of(const Book&, const std::string& id);
std::vector<const Firm*> firms_ranked(const Book&);
inline constexpr int kColours = 8, kEmblems = 8, kMostEach = 2, kMostMembers = 16, kMostFirms = 16, kMostPlaces = 12;

// text. all: for the file; else for the other players
std::string write_book(const Book&, bool all, const std::set<std::string>* here = nullptr);
bool read_book_line(const std::vector<std::string>& fields, Book&);                    // false: not one of these
std::vector<std::vector<std::string>> split_lines(const std::string& text, const std::string& starts);       // the lines that begin so, cut into fields
}  // namespace mm
