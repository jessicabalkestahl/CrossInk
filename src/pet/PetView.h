#pragma once

#include <GfxRenderer.h>

#include "ReadingPet.h"

// Drawing helpers shared by the Pet screen, the Home panel and the sleep screen.
namespace PetView {

constexpr int ART_WIDTH = 300;
constexpr int ART_HEIGHT = 220;
constexpr int SMALL_ART_WIDTH = 210;
constexpr int SMALL_ART_HEIGHT = 154;

// Draws the pet for `mood`, full size or the separately drawn small version.
void drawPet(const GfxRenderer& renderer, int x, int y, ReadingPet::Mood mood, bool small = false);
// Three-segment battery-style energy meter, `bars` filled (1..3).
void drawEnergy(const GfxRenderer& renderer, int x, int y, uint8_t bars);
constexpr int ENERGY_WIDTH = 46;
constexpr int ENERGY_HEIGHT = 20;
// "Lv. N" pill, XP bar and "x / y XP" under it, inside `width`. Returns the height used.
int drawLevel(const GfxRenderer& renderer, int x, int y, int width, const ReadingPet::Status& status);
// Line of the day in quotes, wrapped to `width`, at most `maxLines`. Returns the height used.
int drawLine(const GfxRenderer& renderer, int x, int y, int width, const std::string& line, int maxLines);

}  // namespace PetView
