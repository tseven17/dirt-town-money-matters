// Jobs and companies in the game. What counts and what it pays is core/jobs.cpp; who tells whom is core/desk.cpp.
#include "work.h"
#include "pay.h"
#include "read_file.h"
#include "respawn_rules.h"
#include "upgrades.h"
#include <ctime>

namespace mm {
namespace {
Desk g_desk;
std::wstring g_file;
bool g_ready;                                            // the file was read, or there is none
ULONGLONG g_at, g_save_at;
unsigned g_tried;                                        // the version that was written, or could not be
long long now() { return (long long)time(nullptr); }
std::string text_of(const char* s) { char t[48] = ""; ml->Setting(MOD, s, t, sizeof t); return t; }
}  // namespace

Desk& desk() { return g_desk; }
void work_load(const std::wstring& folder) {
    g_file = folder + L"money_matters_jobs.txt";
    if (!(g_ready = is_missing(g_file))) {
        std::string text;
        if (read_file(g_file, text)) { if (g_desk.read(text)) { g_ready = true; ml->Log(MOD, "jobs: %zu game(s) read", g_desk.kept.size()); } else if (CopyFileW(g_file.c_str(), (g_file + L".broken").c_str(), FALSE)) { g_ready = true; ml->Log(MOD, "jobs: the file cannot be read: kept as money_matters_jobs.txt.broken, starting a new one"); } }
    }
    if (!g_ready) ml->Log(MOD, "jobs: the file cannot be opened: no jobs until the next start, every sale is paid in full");
}
void work_save() {
    if (!g_ready || !g_desk.dirty) return;
    const bool ok = write_file(g_file, g_desk.write());
    static bool told;
    if (!ok && !told) { told = true; ml->Log(MOD, "jobs: cannot write the file (error %lu); trying again", GetLastError()); }
    if (ok) g_desk.dirty = false;
}
void work_account(bool saved) { g_desk.account(saved); }
void work_begin(bool guest, const std::string& uid, const std::string& fresh, int loaded_tick) {
    g_desk.me = g_me.empty() ? "n:" + g_name : g_me; g_desk.name = g_name;
    if (guest) g_desk.begin_guest(); else g_desk.begin_host(uid, fresh, loaded_tick, now());
    g_at = 0;
}
void work_end() { g_desk.end(); }

void work_tick(uintptr_t site, ULONGLONG ms, bool pays_seller, bool share_known) {
    Desk& d = g_desk;
    if (const std::string me = g_me.empty() ? "n:" + g_name : g_me; me != d.me) d.known_as(me);
    d.name = g_name;
    d.real = g_ready && at<uint8_t>(site, up_at::kReal) && !at<uint8_t>(site, up_at::kEditor);
    const std::vector<Who> all = present();
    if (!d.guest) {
        const JobRule usual;
        JobRule r{yes("contracts"), std::clamp(whole_number(text_of("pay outside jobs"), usual.outside), 0, 100), std::clamp(whole_number(text_of("job board size"), usual.places), 3, 10), yes("job deadlines")};
        // where the game pays every sale to the whole crew, and where its pay cannot be reached, nothing is held back: a job brings its bonus only
        if (!share_known || (!pays_seller && all.size() > 1)) r.outside = 100;
        if (!(r == d.rule) || d.on != r.on) { ml->Log(MOD, "jobs: %s, ore outside a job pays %d%%, %d on the board, deadlines %s", r.on ? "on" : "off", r.outside, r.places, r.deadlines ? "on" : "off"); d.version++; }
        d.rule = r; d.on = r.on;
    }
    if (ms >= g_save_at) { g_save_at = ms + 5000; work_save(); }        // its own clock: the scores can have nothing new
    if (ms < g_at) return;
    g_at = ms + 250;
    std::map<std::string, std::string> here;
    for (const Who& w : all) here[w.id] = w.name;
    const Board* b = current();
    d.pass(at<int>(site, off::kTick), now(), here, g_store, d.guest ? nullptr : b);
}
void work_news() {
    const bool tell = yes("job messages");
    for (const News& n : g_desk.news) {
        ml->Log(MOD, "jobs: %s", n.text.c_str());
        if (tell) ml->Toast(n.text.c_str());
        if (n.kind == 'd' || n.kind == 'f') for (const Task& t : g_desk.book.past) if (t.o.n == n.job && tell) job_pop(t, n.money);
    }
    g_desk.news.clear();
}
void work_pay(uintptr_t site) {
    const double m = g_desk.due(account_watched());
    if (!(m > 0)) return;
    pay_give(site, m);
    ml->Log(MOD, "pay: %.2f from jobs, %.2f in the account", m, at<double>(site, pay_at::kMoney));
    work_save();                                         // before the game writes the account: else a crash would pay it again
    changed();
}
void work_fault(uintptr_t site) {
    if (g_desk.guest) { g_desk.end(); work_pay(site); }
    work_save();
}
Delivery work_sale(const Sale& s, bool truck) { Delivery d; d.tick = s.tick; d.id = s.id; d.money = s.money; d.tonnes = s.tonnes; d.ores = s.ores; d.truck = truck; return d; }
double work_nobodys(double money, const std::string& id) { return g_desk.nobodys(money, id); }
void work_ask(const Ask& a) {
    std::lock_guard<std::recursive_mutex> l(g_lock);
    static ULONGLONG last;
    const ULONGLONG ms = GetTickCount64();
    if (ms - last < 300) return;                         // a double click
    last = ms;
    g_desk.ask(a, now());
}
void work_view(View& v) {
    v.jobs = g_desk.book;
    v.jobs.lots.clear(); v.jobs.drawn.clear(); v.jobs.decided.clear();
    v.rule = g_desk.rule; v.jobs_on = g_desk.on && g_desk.real; v.jobs_heard = g_desk.heard(); v.rule_known = g_desk.real; v.asking = g_desk.waiting();
    v.firm_names = yes("company names");
    v.outside_set = std::clamp(whole_number(text_of("pay outside jobs"), JobRule{}.outside), 0, 100);
    if (v.guest && v.no_host_mod) v.jobs_on = false;
}
static Ores prices_now(uintptr_t site) {                 // read each time: they change while the game runs
    Ores prices;
    const List m = at<List>(site, off::kMaterials);
    for (uint64_t i = 0; i < m.n && m.n <= 64; i++) if (const std::string n = material_name(site, i); !n.empty()) prices[n] = worth(site, i, 1);
    return prices;
}
void work_peer_sale(uintptr_t site, const Sale& s) { const Ores p = prices_now(site); g_desk.peer_sale(work_sale(s, false), &p); }
void work_hear_guest(uintptr_t site, const std::string& text, const std::string& from, const std::string& name) { g_desk.hear_guest(text, from, name, now(), prices_now(site)); }
std::string work_say(const std::set<std::string>& here) {
    // should it not work, it is told all the same: the next run's number puts right what a crash then takes back
    if (!g_desk.guest && g_desk.version != g_tried) { g_tried = g_desk.version; work_save(); }
    return g_desk.say(here);
}
}  // namespace mm
