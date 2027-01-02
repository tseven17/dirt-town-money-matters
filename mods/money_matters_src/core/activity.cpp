#include "activity.h"
#include "largest_first.h"
#include <algorithm>
#include <cmath>

namespace mm {
namespace {
constexpr double kMostStep = 5;                          // seconds between looks: more is a clock that jumped
constexpr double kMoving = 0.4, kRollFast = 3.4;         // m/s; faster than 12 km/h a roller is on its way somewhere
constexpr double kHands = 10;                            // seconds after which nobody is at the controls any more
constexpr double kCycle = 60, kReach = 25;               // a digging cycle is no longer; a truck is loaded this soon after the cut
constexpr double kLoaded = 0.3;                          // tonnes in a bed: less is what sticks to it
constexpr size_t kMachinesEach = 400;

// how long a stop still belongs to the job: a digger swings, a dozer backs up for the next push
double hold(Job j) {
    switch (j) {
    case Job::Dig: case Job::Load: return 15;
    case Job::Push: case Job::Grade: return 12;
    case Job::Plant: return 10;
    case Job::Haul: case Job::Tow: return 8;
    case Job::Roll: case Job::RollStill: return 6;
    case Job::Empty: return 5;
    case Job::Travel: case Job::Other: return 4;
    default: return 0;
    }
}
bool cycles(Job j) { return j == Job::Dig || j == Job::Load || j == Job::Push || j == Job::Grade; }
bool weak(Job j) { return j == Job::Travel || j == Job::Empty || j == Job::Other || j == Job::Idle; }
}  // namespace

const JobKind& job_kind(int j) {
    static const JobKind k[kJobs] = {
        {TrMark("Digging"), TrMark("Its bucket or cutter took ground"), TrMark("Digger")},
        {TrMark("Loading"), TrMark("What it dug went into a truck or a hopper"), TrMark("Loader")},
        {TrMark("Pushing"), TrMark("Ground moved in front of the blade, and backing up for the next push"), TrMark("Dozer hand")},
        {TrMark("Grading"), TrMark("A grader's blade cut or spread ground"), TrMark("Grader hand")},
        {TrMark("Compacting"), TrMark("A roller drove with its drum vibrating"), TrMark("Roller hand")},
        {TrMark("Rolling, no vibration"), TrMark("A roller drove slowly with a still drum"), TrMark("Roller hand")},
        {TrMark("Hauling"), TrMark("Driving with something in the bed, being loaded and tipping"), TrMark("Hauler")},
        {TrMark("Driving empty"), TrMark("A truck with nothing in the bed"), TrMark("Hauler")},
        {TrMark("Towing and carrying"), TrMark("Another machine came along, on a rope, a hook or a trailer"), TrMark("Recovery driver")},
        {TrMark("Running a plant"), TrMark("At the controls while material went through"), TrMark("Plant operator")},
        {TrMark("Driving"), TrMark("On the way in a machine without a load"), TrMark("Driver")},
        {TrMark("Other work"), TrMark("The controls were used, but nothing was dug, moved or driven"), nullptr},
        {TrMark("Engine on, standing"), TrMark("Nothing moved and nobody touched the controls for ten seconds"), nullptr},
        {TrMark("On foot"), TrMark("Walking around the site. Not part of the hours in machines"), nullptr}};
    static const JobKind before = {TrMark("Before this was measured"), TrMark("Hours from the game's logbook, from before Money Matters 1.3 or without it"), nullptr};
    return j >= 0 && j < kJobs ? k[j] : before;
}

double Work::seated() const { double s = 0; for (int j = 0; j < kSeated; j++) s += all[j].s; return s; }
double Work::driven_m() const { double m = 0; for (int j = 0; j < kSeated; j++) m += all[j].m; return m; }
void Work::add(Job job, const std::string& machine, const Done& d, double sign) {
    if (job == Job::None) return;
    const int j = (int)job;
    auto put = [&](Done& o) { o.s = std::max(0.0, o.s + sign * d.s); o.t = std::max(0.0, o.t + sign * d.t); o.m = std::max(0.0, o.m + sign * d.m); };
    put(all[j]);
    if (!machine.empty() && (by[j].count(machine) || by[j].size() < kMachinesEach)) put(by[j][machine]);
}
void Mud::add(const Mud& o) { s += o.s; stuck += o.stuck; times += o.times; rescues += o.rescues; earned += o.earned; }
void MudWatch::look(uint64_t m, const Mud& now, Mud& all, Mud& here) {
    if (!std::isfinite(now.s) || !std::isfinite(now.stuck)) { machine_ = 0; return; }
    if (m && m == machine_ && now.s >= was_.s && now.stuck >= was_.stuck && now.times >= was_.times) {      // less than before: another map
        const Mud more{std::min(now.s - was_.s, 5.0), std::min(now.stuck - was_.stuck, 5.0), std::min(now.times - was_.times, 1)};       // it looks a few times a second
        all.add(more); here.add(more);
    }
    machine_ = m; was_ = now;
}
void Work::add(const Work& o) {
    mud.add(o.mud);
    for (int j = 0; j < kJobs; j++) {
        all[j].s += o.all[j].s; all[j].t += o.all[j].t; all[j].m += o.all[j].m;
        for (auto& [n, d] : o.by[j]) if (by[j].count(n) || by[j].size() < kMachinesEach) { Done& b = by[j][n]; b.s += d.s; b.t += d.t; b.m += d.m; }
    }
}
std::vector<Part> parts_of(const Work& w, double hours) {
    std::vector<Part> v;
    const double known = w.seated(), all = std::max(known, hours * 3600);
    if (!(all > 0)) return v;
    for (int j = 0; j < kSeated; j++) if (w.all[j].s > 0) v.push_back({j, w.all[j].s, w.all[j].s / all});
    largest_first(v, [](const Part& a) { return a.s; });
    if (all - known > 1) v.push_back({kJobs, all - known, (all - known) / all});       // under a second is only the file's rounding
    return v;
}

bool hands_on(const float* f, int n) {                       // pedal, wheel, brake, tracks; from 20 on the controls of a modded machine, its W and S too
    for (int k = 0; k < n; k++) if ((k < 2 || k == 4 || k == 12 || k == 13 || k >= 20) && std::fabs(f[k]) > 0.05f) return true;
    return false;
}
Job Detector::look(const Look& l, Work& all, Work& here) {
    if (!have_ || l.seated != was_.seated || l.index != was_.index || l.machine != was_.machine) {       // another seat, or the first look
        *this = {};
        have_ = true; was_ = l; mark_ = l.bed_t;
        return job_;
    }
    const double ds = l.s - was_.s, cut = l.t - was_.t;
    double d[3];
    for (int i = 0; i < 3; i++) d[i] = l.at[i] - was_.at[i];
    const double bed_was = was_.bed_t;
    if (ds == 0) {                                       // engine off, paused, or the logbook does not count: what the hands did is kept for the next look
        const bool turned = was_.turned || l.turned;
        was_ = l; was_.turned = turned;
        return job_ = Job::None;
    }
    const bool turned = l.turned || was_.turned;
    was_ = l; was_.turned = false;
    if (!(ds > 0) || ds > kMostStep || !std::isfinite(cut)) { path_.clear(); job_ = Job::None; cycle_ = {}; mark_ = l.bed_t; return job_; }
    clock_ += ds;
    double step = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(step <= 3 + 45 * ds)) {                        // put back on its wheels, fetched by the station: not driven
        step = 0; path_.clear(); job_ = Job::None; cycle_ = {}; mark_ = l.bed_t;
    } else path_.push_back({ds, {d[0], d[1], d[2]}});
    double span = 0, far[3] = {};                        // how far it got, not how much it shook
    for (const Step& p : path_) { span += p.s; for (int i = 0; i < 3; i++) far[i] += p.d[i]; }
    while (path_.size() > 1 && span - path_.front().s >= 1.5) { span -= path_.front().s; for (int i = 0; i < 3; i++) far[i] -= path_.front().d[i]; path_.pop_front(); }
    const double speed = span > 0 ? std::sqrt(far[0] * far[0] + far[1] * far[1] + far[2] * far[2]) / span : 0;
    const bool moving = speed > kMoving;
    if (moving) moved_ = clock_;

    if (!l.seated) {                                     // standing about for longer than half a minute is not walking the site
        job_ = clock_ - moved_ < 30 ? Job::Foot : Job::None;
        if (job_ == Job::Foot) { const Done w = {ds, 0, moving ? step : 0}; all.add(job_, "", w); here.add(job_, "", w); }
        return job_;
    }
    if (turned || (l.pressed && moving)) turned_ = clock_;     // a pedal that something leans on moves nothing and is no hand
    const bool hands = clock_ - turned_ < kHands, dug = cut > 1e-4, drives = moving && hands;

    Job is = Job::Idle;
    double tonnes = 0;
    if (l.bed) {                                         // what was put in, by its high-water mark: loose ore rolling about is not loading
        if (l.bed_t > mark_ + 0.2) { if (mark_ < l.bed_t) tonnes = l.bed_t - mark_; mark_ = l.bed_t; }
        else if (l.bed_t < std::max(kLoaded, mark_ * 0.7)) mark_ = l.bed_t;
    }
    const bool bed_works = l.bed && std::fabs(l.bed_t - bed_was) > 0.05;
    if (l.plant) is = Job::Plant;
    else if (l.trade == Trade::Roller && drives && (l.vibrates || speed < kRollFast)) is = l.vibrates ? Job::Roll : Job::RollStill;
    else if (dug && l.trade == Trade::Grader) is = l.bed ? Job::Dig : Job::Grade;       // with a bed it is a scraper
    else if (dug && l.trade == Trade::Dozer) is = Job::Push;
    else if (dug && !l.bed && (l.trade != Trade::Any || !moving)) is = Job::Dig;
    else if (dug && !l.bed) is = Job::Push;
    else if (l.pulls && drives) is = Job::Tow;
    else if (bed_works || (l.bed && l.bed_t > kLoaded && drives)) is = Job::Haul;
    else if (l.bed && drives) is = Job::Empty;
    else if (drives) is = Job::Travel;
    else if (hands && turned_ > clock_ - 4) is = Job::Other;
    if (is == Job::Dig) cut_ = clock_;

    const Job before = job_;
    const bool still = before != Job::None && clock_ - seen_ < hold(before);
    if (is == Job::Idle) job_ = still ? before : Job::Idle;
    else if (still && cycles(before) && weak(is)) job_ = before;
    else { job_ = is; seen_ = clock_; }
    // until ten seconds without a hand have gone by it is not known that nobody is there
    if (is == Job::Idle && !still && hands) job_ = before == Job::None ? Job::Idle : before;

    Done w = {ds, 0, moving && job_ != Job::Idle ? step : 0};      // shoved along by another machine is not driven
    if (job_ == Job::Dig || job_ == Job::Load || job_ == Job::Push || job_ == Job::Grade) w.t = std::max(0.0, cut);
    else if (job_ == Job::Haul) w.t = tonnes;
    all.add(job_, l.machine, w); here.add(job_, l.machine, w);
    if (job_ == Job::Dig) { cycle_.s += ds; cycle_.t += w.t; cycle_.m += w.m; }
    else if (job_ != Job::Load) cycle_ = {};
    if (cycle_.s > kCycle) { const double k = kCycle / cycle_.s; cycle_.s *= k; cycle_.t *= k; cycle_.m *= k; }
    if (l.filled && (job_ == Job::Dig || job_ == Job::Load) && clock_ - cut_ < kReach) {       // it was loading all along
        for (Work* o : {&all, &here}) { o->add(Job::Dig, l.machine, cycle_, -1); o->add(Job::Load, l.machine, cycle_); }
        cycle_ = {};
        job_ = Job::Load; seen_ = clock_;
    }
    return job_;
}
}  // namespace mm
