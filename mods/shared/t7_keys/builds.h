// The two game builds our mods know. Every mod is built twice from the same source, into two DLLs in the same folder: <mod>.dll for the public game, and
// with T7_STAGING5 defined <mod>_staging5.dll for the beta branch staging5. The loader loads both; the one for the other game rests without a word.
#pragma once
#include <cstring>
#ifdef T7_STAGING5
#define T7_BUILD "d92831bb5c11"
#else
#define T7_BUILD "8bc760ee0dcf"
#endif
#define T7_OUR_BUILDS "8bc760ee0dcf (public) and d92831bb5c11 (staging5)"      // for the log line of a game build that neither is made for

namespace t7 {
inline bool MyBuild(const char* game) { return !strcmp(game, T7_BUILD); }
// Another DLL of ours is there for this game, or says that there is none: this one keeps quiet
inline bool Quiet(const char* game) {
#ifdef T7_STAGING5
    return !MyBuild(game);
#else
    return !strcmp(game, "d92831bb5c11");
#endif
}
}  // namespace t7
