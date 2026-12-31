#pragma once
#include <filesystem>
#include <string_view>

// Appends one timestamped line to <asi folder>\WeaponProbe\WeaponProbe.log.
// Thread-safe; never throws.
void logLine(std::string_view line);
// <asi folder>\WeaponProbe
std::filesystem::path logFolder();
