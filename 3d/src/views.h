// The game's views of a place, as pictures to paint its model from.
#pragma once
#include "bake.h"
#include "resources.h"

// large: how many of them are ones the AI upscaler made (UPSCALED2.DAT, UPSCALED.DAT).
std::vector<Shot> views(const dl::Resources& res, const std::string& place, int& large);
