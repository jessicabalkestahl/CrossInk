#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"

// Mochi, the reading pet. Everything except hibernation is derived from the
// reading stats CrossInk already keeps, so the pet needs no per-page hooks.
namespace ReadingPet {

enum class Mood : uint8_t { Sad, Curious, Happy, Hibernating };

constexpr uint8_t MAX_HIBERNATION_DAYS = 3;
constexpr uint32_t HAPPY_MINUTES_TODAY = 15;
constexpr uint32_t XP_PER_FINISHED_BOOK = 100;

struct Status {
  Mood mood = Mood::Curious;
  uint8_t energyBars = 2;  // 1..3, drawn next to the pet
  uint16_t level = 1;
  uint32_t xpIntoLevel = 0;
  uint32_t xpForNextLevel = 100;
  uint16_t streak = 0;  // Includes days paused by hibernation (they neither count nor break it).
  uint32_t minutesToday = 0;
  uint8_t hibernationDaysLeft = MAX_HIBERNATION_DAYS;
  uint8_t hibernationDaysRemaining = 0;  // Days left in the current hibernation, including today.
  bool hasClock = false;
  bool readToday = false;
};

// Name shown on screen: the user's choice, or "Mochi".
const char* name();

// Loads stats and pet state, applies automatic changes (level-up refills,
// reading wakes Mochi, finished hibernations) and returns the current status.
Status evaluate();
Status evaluate(const GlobalReadingStats& stats);

// Line of the day for the current mood. Stable for the whole reading day.
std::string lineOfTheDay(const Status& status);

// Hibernates from today for `days` (1..days left). Returns false if not possible.
bool hibernate(uint8_t days);
// Ends hibernation now; unused future days are refunded.
bool wakeUp();

// Current streak with hibernated days bridged. Used everywhere the streak is shown.
uint16_t streakWithPauses(uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                          const ReadingStatsDate* readingDay);

// XP curve: level n -> n+1 costs 100 + 50 * (n - 1).
uint32_t xpForLevel(uint16_t level);
void levelFromXp(uint32_t xp, uint16_t& level, uint32_t& xpIntoLevel, uint32_t& xpForNext);

}  // namespace ReadingPet
