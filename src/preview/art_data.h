#pragma once
#include <cstddef>
#include <span>

// The art file inside the module this code is in; empty if it is missing.
std::span<const std::byte> artFile();
