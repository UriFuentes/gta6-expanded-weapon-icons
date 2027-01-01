#pragma once

// How the game's functions are called, and how it calls ours. The game is a Windows program; on Linux
// the mod is not.
#ifndef GAMEAPI
#ifdef _WIN32
#define GAMEAPI
#else
#define GAMEAPI __attribute__((ms_abi))
#endif
#endif
