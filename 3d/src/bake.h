// Paints a room's model from the game's views.
#pragma once
#include "room.h"
#include <functional>

struct Picture { int w = 0, h = 0; std::vector<uint32_t> px; };   // 0xAARRGGBB, all of a view
struct Shot { Camera camera; Picture picture; int number = 0; bool aside = false; int object = 0; };   // number: from 1, as the game has them; aside: only to paint from; object: that lies in it

struct Atlas { int size = 0; std::vector<uint32_t> px; };   // 0xAABBGGRR (bytes R G B A); A: how light it is painted round about

// Gives each patch its place in a texture `size` wide and high, and turns its u and v into that. If
// they don't fit, all get less detail. Returns the detail given, 1 for what they asked.
float pack(Room& room, int size);

// Each point of the texture is taken from the views that show it, the sharpest above all; not
// where something stands before it. What no view shows is filled in from round about.
// things: those views with an object in them that a piece is cut from.
Atlas bake(const Room& room, const std::vector<Shot>& shots, const std::vector<Shot>& things, int size, const std::function<void(float)>& progress = {});

// The model as a camera has it: how far off everything is, w x h (for bake, and tests). swell: glasses and candles
// made so much fatter, as they never stand quite where the views have them.
std::vector<float> depths(const Room& room, const Camera& c, int w, int h, std::vector<int>* which = nullptr, float swell = 0);
