// staging5 keeps some of the site's numbers in objects of their own, by pointer from the site: a made-up site gets one of each. Nothing to do for the public build
#pragma once
#include "mm.h"
#ifdef T7_STAGING5
constexpr uint32_t On(uint32_t, uint32_t beta) { return beta; }           // On(public, staging5)
#else
constexpr uint32_t On(uint32_t game, uint32_t) { return game; }
#endif
static bool make_boxes(uintptr_t site) {
    static uint8_t made[4][0x200]; int i = 0;
    for (uint32_t o : {mm::off::kAccountBox, mm::off::kFeedBox, mm::off::kShopBox, mm::off::kStartBox}) if (o) *(uintptr_t*)(site + o) = (uintptr_t)made[i++];
    return true;
}
