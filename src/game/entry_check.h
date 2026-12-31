#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

#include "game/addresses.h"

// What is at the start of a game function when the probe looks.
enum class EntryState {
  original,
  hooked,  // starts with another mod's jump; calling it goes through that mod, as the game does
  unknown,
};

inline EntryState checkEntry(const rva::Bytes16& live, const rva::Bytes16& expected) {
  if (live == expected) return EntryState::original;
  std::size_t jump = 0;
  if (live[0] == 0xE9) jump = 5;                                       // jmp rel32
  else if (live[0] == 0xFF && live[1] == 0x25) jump = 6;               // jmp [rip + x]
  else if (live[0] == 0x48 && live[1] == 0xB8 && live[10] == 0xFF && live[11] == 0xE0)
    jump = 12;                                                         // mov rax, x; jmp rax
  if (!jump) return EntryState::unknown;
  // jmp [rip + 0] keeps its target in the eight bytes behind it.
  if (jump == 6 && !live[2] && !live[3] && !live[4] && !live[5]) jump = 14;
  // The rest is the game's own, or filler up to the next whole instruction.
  for (std::size_t i = jump; i < live.size(); ++i)
    if (live[i] != expected[i] && live[i] != 0x90 && live[i] != 0xCC) return EntryState::unknown;
  return EntryState::hooked;
}

inline std::string bytesText(const rva::Bytes16& bytes) {
  std::string s;
  char b[4];
  for (const std::uint8_t v : bytes) {
    std::snprintf(b, sizeof b, "%02X", v);
    s += s.empty() ? "" : " ";
    s += b;
  }
  return s;
}
