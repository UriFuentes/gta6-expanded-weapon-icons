#pragma once
#include <algorithm>
#include <stdexcept>

#include "preview/art_data.h"
#include "preview/gun_art.h"

// The real art, from this program's own copy of the file.
inline std::span<const GunArt> art() {
  static const bool ok = loadGunArt(artFile());
  if (!ok) throw std::runtime_error("art file");
  return allGunArt();
}
inline const PartArt& partOf(std::uint64_t picture, std::uint32_t part) {
  const auto parts = gunWithPicture(picture)->parts;
  const auto p = std::ranges::find(parts, part, &PartArt::part);
  if (p == parts.end()) throw std::runtime_error("no such part");
  return *p;
}
inline Drawing draw(const PartArt& p, float scale) {
  const PartArt* one[]{&p};
  return drawParts(one, scale);
}
