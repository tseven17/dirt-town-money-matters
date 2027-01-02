// Only who delivers is paid (game/pay.cpp), and its game addresses.
#pragma once
#include "../core/scores.h"
#include "addresses.h"
#include <stdint.h>

namespace mm {
struct Who;
void pay_start();
void pay_set(bool on);                                   // the host's choice: this player's own, or as a guest what the host sent
bool pay_on();
bool pay_available(const char** why = nullptr);
Share pay_share(uintptr_t site, bool own, bool truck, int crew, bool others = false);          // for the sale that is about to be booked. others: share_of's
void pay_unsure(bool unsure, bool on);                   // as a guest: the host has not said yet what holds. When it has: whether the rule is on
void pay_next(Share);                                    // around the game's booking
void pay_new_game(const PayList& had = {});              // on the host: a loaded game goes on with its sums, as a new run
void pay_present(const std::vector<Who>&, unsigned long long ms);           // on the host, every tick: who is here
bool pay_settle();                                       // on the host, before the file is written for the last time. true: there is something new
void pay_account(bool saved);                            // the game has written the account; or a game starts with it as it was written last
void pay_end();                                          // no game any more
PayTaken& pay_taken();                                   // for the file
void pay_give(uintptr_t site, double money);
void pay_truck(const std::vector<Sale>&, const std::string& me);            // on the host: a truck's money, by who filled it
void pay_rename(const std::string& from, const std::string& to);
PayList pay_list(bool on);                               // on the host: for the guests
void pay_reward(const std::string& id, double money, const std::string& me);      // on the host: for a rescue, paid as a truck's part is
void pay_reward_told(double money);                      // on the game of who gets it: this much of what comes next is that
bool pay_heard(const PayList&, const std::string& me);   // as a guest. true: there is something new
bool pay_grown();                                        // on the host: a guest's sum went up since the last look
bool pay_tick(uintptr_t site);                           // puts what is due in the account. true: it did

#ifndef T7_STAGING5                                      // those of staging5: addresses_staging5.h
// dirttown.exe build 8bc760ee0dcf; tests/pay_tests.inc checks them on the file
namespace pay_at {
inline constexpr uint32_t kOwnCall = 0xF571A7, kPeerCall = 0xFAA34C, kShare = 0x72CB10;      // double (double total, int crew, floats* [pay] crew)
inline constexpr uint32_t kCrewCount = 0x16330;          // on the site: u64, 0 alone
inline constexpr uint32_t kMoney = 0x114D0, kEarned = 0x114E0;              // on the site: doubles, this player's account and what sales brought this session
}  // namespace pay_at
#endif
}  // namespace mm
