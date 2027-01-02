#pragma once
#include <cstdint>

#include "game/call.h"

using RenderFn = std::uintptr_t (GAMEAPI *)(void*, void*, void*, void*);

// Pictures of the game that are drawn fully transparent. Their own opacity is never changed where
// the game can see it: the game fades the pictures on the weapon wheel in itself, and neither that
// nor the mod may take the other's number for its own.
// Any thread. After either, the picture has to be marked for redrawing its colour.
void setPictureHidden(std::uintptr_t picture, bool hidden);
bool isPictureHidden(std::uintptr_t picture);

// In place of the game's function that redraws a picture.
std::uintptr_t renderPicture(RenderFn game, void* picture, void* a, void* b, void* c);
