#pragma once
#include "game/image.h"

// Checks the game and starts watching. False: the probe stays idle.
bool probeStart(const ImageInfo& image);
// Looks at the screen once. Call it over and over from one thread that is not the game's.
void probeScan(bool snapshotAsked);
