#pragma once
#include <optional>

#include "game/image.h"

// Looks for the running game in this process, for launchers that do not tell where it is.
std::optional<ImageInfo> findMappedTitle();
