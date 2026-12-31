#pragma once

// steps of 1/60 s; everything periodic loops over LoopSteps

#include "EffectConstants.h"

static const uint LoopSteps = CROWY_EFFECT_LOOP_STEPS;

float loopPhase(uint step, uint cycles) {
    return float((step * cycles) & (LoopSteps - 1u)) / float(LoopSteps);
}
