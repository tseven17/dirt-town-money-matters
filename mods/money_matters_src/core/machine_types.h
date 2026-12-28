// Money Matters: the classes of machines on a card, and how each works. The rules are Vehicle Search's (its core/types.*):
// they read a machine's name and, for one from a mod, what it is built of. No game code.
#pragma once
#include "activity.h"
#include <string>

namespace vs { struct Parts; }
namespace mm {
inline constexpr int kClasses = 14;                      // the numbers are in the scores file and in messages: only add at the end
const char* class_name(int);
bool file_matters(const std::string& id, const std::string& name, int kind);          // the name does not tell the class: what the machine is built of would
int class_of(const std::string& id, const std::string& name, int kind = 0, const vs::Parts* parts = nullptr, const std::string& mod = "");      // kind: 0 vehicle, 1 attachment, 2 trailer, 3 pipe
Trade trade_of_class(int);
}  // namespace mm
