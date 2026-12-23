// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "runtime.h"

static uint32_t bits(float f){uint32_t x;memcpy(&x,&f,4);return x;}

// Native screen effects share the breath timing used by light and prompts.
static const unsigned effect[]={0xf337356a,0x3d080164,0x3719007b,0x0e9531a5,0x09e55784};
static unsigned ownedEffects;
static void stop_fx(int i) {
    if(ownedEffects&(1u<<i)) {
        if(VAL(FX_ON,effect[i])) CALL(FX_STOP,effect[i]);
        ownedEffects&=~(1u<<i);
    }
}
static void start_fx(int i) {
    if(!cfg.fx || VAL(FX_ON,effect[i]))return;
    CALL(FX,effect[i]); ownedEffects|=1u<<i;
}
