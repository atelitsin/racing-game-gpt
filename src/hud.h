#pragma once
#include "camera.h"
#include "gamestate.h"

void DrawHud(const Race& race, const CarState& car, const CarSpec& spec, View view, int selection,
             bool canSelectTrack, bool controlsOpen);
