// Jobs and companies in the game: the desk, its settings, its file (mod_configs\money_matters_jobs.txt) and its messages to this player.
#pragma once
#include "mm.h"
#include "desk.h"

namespace mm {
Desk& desk();
void work_load(const std::wstring& folder);              // once, when the scores were read
void work_save();
void work_account(bool saved);                           // the game has written the account; or a game starts with it as it was written last
void work_begin(bool guest, const std::string& uid, const std::string& fresh, int loaded_tick);
void work_end();
void work_tick(uintptr_t site, unsigned long long ms, bool pays_seller, bool share_known);     // pays_seller: only who delivers is paid
void work_news();                                        // shows what the desk has to tell
void work_pay(uintptr_t site);                           // puts what jobs owe this player in the account
void work_fault(uintptr_t site);                         // the mod stops: what is held back is paid
Delivery work_sale(const Sale&, bool truck);
double work_nobodys(double money, const std::string& id);
void work_ask(const Ask&);                               // this player's wish, from the panel
void work_peer_sale(uintptr_t site, const Sale&);        // on the host: a guest's, as the game tells it
std::string work_say(const std::set<std::string>& here); // for the others. What it tells is in the file first
void work_hear_guest(uintptr_t site, const std::string& text, const std::string& from, const std::string& name);
void work_view(View&);                                   // a copy for the panel
void job_pop(const Task&, double mine);                  // panel.cpp: a receipt
}  // namespace mm
