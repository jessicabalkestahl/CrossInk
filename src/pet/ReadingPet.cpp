#include "ReadingPet.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "activities/reader/DailyReadingStats.h"

namespace ReadingPet {
namespace {

constexpr char STATE_PATH[] = "/.crosspoint/pet.json";
constexpr uint8_t STATE_VERSION = 1;
// Hibernated days older than the reading history window can never matter again.
constexpr uint32_t PAUSED_DAY_RETENTION = READING_HISTORY_DAYS + 7;
constexpr size_t MAX_PAUSED_DAYS = 256;

struct State {
  bool loaded = false;
  uint8_t daysLeft = MAX_HIBERNATION_DAYS;
  uint16_t lastLevel = 0;            // 0 = never evaluated
  uint32_t wokeOn = 0;               // Reading day Mochi was woken early; that day stays paused but Mochi is awake.
  std::vector<uint32_t> pausedDays;  // Sorted reading-day indexes covered by hibernation.
};

// One small process-lifetime copy: Home, the Pet screen and the sleep screen
// all evaluate the pet, and re-reading the SD file each time would be wasteful.
State& state() {
  static State s;
  return s;
}

void loadState() {
  State& s = state();
  if (s.loaded) return;
  s.loaded = true;
  std::string json;
  if (!Storage.exists(STATE_PATH) || !Storage.readFileToString("PET", STATE_PATH, 4096, json)) return;
  JsonDocument doc;
  if (deserializeJson(doc, json)) {
    LOG_ERR("PET", "Ignoring unreadable %s", STATE_PATH);
    return;
  }
  s.daysLeft = std::min<uint8_t>(doc["daysLeft"] | MAX_HIBERNATION_DAYS, MAX_HIBERNATION_DAYS);
  s.lastLevel = doc["lastLevel"] | 0;
  s.wokeOn = doc["wokeOn"] | 0u;
  s.pausedDays.clear();
  JsonArrayConst paused = doc["paused"].as<JsonArrayConst>();
  s.pausedDays.reserve(std::min<size_t>(paused.size(), MAX_PAUSED_DAYS));
  for (JsonVariantConst day : paused) {
    if (s.pausedDays.size() >= MAX_PAUSED_DAYS) break;
    s.pausedDays.push_back(day.as<uint32_t>());
  }
  std::sort(s.pausedDays.begin(), s.pausedDays.end());
}

bool saveState() {
  const State& s = state();
  JsonDocument doc;
  doc["v"] = STATE_VERSION;
  doc["daysLeft"] = s.daysLeft;
  doc["lastLevel"] = s.lastLevel;
  doc["wokeOn"] = s.wokeOn;
  JsonArray paused = doc["paused"].to<JsonArray>();
  for (const uint32_t day : s.pausedDays) paused.add(day);
  String out;
  serializeJson(doc, out);
  if (!Storage.writeFile(STATE_PATH, out)) {
    LOG_ERR("PET", "Failed to save %s", STATE_PATH);
    return false;
  }
  return true;
}

bool isPaused(const uint32_t day) {
  const auto& days = state().pausedDays;
  return std::binary_search(days.begin(), days.end(), day);
}

bool historyHasDay(const uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                   const uint32_t day) {
  if (day > anchorDay) return false;
  const uint32_t index = anchorDay - day;
  if (index >= READING_HISTORY_DAYS) return false;
  return (bits[index / 8] & static_cast<uint8_t>(1u << (index % 8))) != 0;
}

uint8_t pausedFrom(const uint32_t today) {
  const auto& days = state().pausedDays;
  return static_cast<uint8_t>(std::count_if(days.begin(), days.end(), [today](uint32_t d) { return d >= today; }));
}

// Days Mochi will still be asleep, counting today unless it was woken today.
uint8_t sleepingDaysFrom(const uint32_t today) {
  const bool asleepToday = isPaused(today) && state().wokeOn != today;
  return static_cast<uint8_t>(pausedFrom(today + 1) + (asleepToday ? 1 : 0));
}

// Removes paused days at or after `from` and refunds them. Returns how many were removed.
uint8_t refundPausedFrom(const uint32_t from) {
  State& s = state();
  const auto first = std::lower_bound(s.pausedDays.begin(), s.pausedDays.end(), from);
  const auto removed = static_cast<uint8_t>(std::distance(first, s.pausedDays.end()));
  s.pausedDays.erase(first, s.pausedDays.end());
  s.daysLeft = static_cast<uint8_t>(std::min<int>(MAX_HIBERNATION_DAYS, s.daysLeft + removed));
  return removed;
}

bool currentReadingDay(ReadingStatsDateTime& now, ReadingStatsDate& readingDay, uint32_t& todayIndex) {
  if (!getCurrentLocalReadingStatsDateTime(now)) return false;
  readingDay = toReadingDayDateTime(now).date;
  todayIndex = readingStatsDayIndex(readingDay);
  return true;
}

struct LineSet {
  const StrId* ids;
  size_t count;
};

constexpr StrId SAD_LINES[] = {StrId::STR_PET_SAD_1, StrId::STR_PET_SAD_2, StrId::STR_PET_SAD_3, StrId::STR_PET_SAD_4,
                               StrId::STR_PET_SAD_5, StrId::STR_PET_SAD_6, StrId::STR_PET_SAD_7, StrId::STR_PET_SAD_8};
constexpr StrId CURIOUS_LINES[] = {StrId::STR_PET_CURIOUS_1, StrId::STR_PET_CURIOUS_2, StrId::STR_PET_CURIOUS_3,
                                   StrId::STR_PET_CURIOUS_4, StrId::STR_PET_CURIOUS_5, StrId::STR_PET_CURIOUS_6,
                                   StrId::STR_PET_CURIOUS_7, StrId::STR_PET_CURIOUS_8};
constexpr StrId HAPPY_LINES[] = {StrId::STR_PET_HAPPY_1, StrId::STR_PET_HAPPY_2, StrId::STR_PET_HAPPY_3,
                                 StrId::STR_PET_HAPPY_4, StrId::STR_PET_HAPPY_5, StrId::STR_PET_HAPPY_6,
                                 StrId::STR_PET_HAPPY_7, StrId::STR_PET_HAPPY_8};
constexpr StrId SLEEP_LINES[] = {StrId::STR_PET_SLEEP_1, StrId::STR_PET_SLEEP_2, StrId::STR_PET_SLEEP_3,
                                 StrId::STR_PET_SLEEP_4, StrId::STR_PET_SLEEP_5, StrId::STR_PET_SLEEP_6};

LineSet linesFor(const Mood mood) {
  switch (mood) {
    case Mood::Sad:
      return {SAD_LINES, std::size(SAD_LINES)};
    case Mood::Happy:
      return {HAPPY_LINES, std::size(HAPPY_LINES)};
    case Mood::Hibernating:
      return {SLEEP_LINES, std::size(SLEEP_LINES)};
    case Mood::Curious:
    default:
      return {CURIOUS_LINES, std::size(CURIOUS_LINES)};
  }
}

}  // namespace

const char* name() { return SETTINGS.petName[0] != '\0' ? SETTINGS.petName : "Mochi"; }

uint32_t xpForLevel(const uint16_t level) { return 100u + 50u * static_cast<uint32_t>(level > 0 ? level - 1 : 0); }

void levelFromXp(uint32_t xp, uint16_t& level, uint32_t& xpIntoLevel, uint32_t& xpForNext) {
  level = 1;
  while (level < 999 && xp >= xpForLevel(level)) {
    xp -= xpForLevel(level);
    ++level;
  }
  xpIntoLevel = xp;
  xpForNext = xpForLevel(level);
}

uint16_t streakWithPauses(const uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                          const ReadingStatsDate* readingDay) {
  if (!readingDay || !readingDay->isValid()) return computeReadingHistoryCurrentStreak(anchorDay, bits, readingDay);
  loadState();
  const uint32_t today = readingStatsDayIndex(*readingDay);
  // Not having read yet today never breaks the streak; start from yesterday.
  uint32_t day = historyHasDay(anchorDay, bits, today) || isPaused(today) ? today : today - 1;
  uint16_t streak = 0;
  for (uint32_t steps = 0; steps < READING_HISTORY_DAYS && day > 0; ++steps, --day) {
    if (historyHasDay(anchorDay, bits, day)) {
      ++streak;
    } else if (!isPaused(day)) {
      break;
    }
  }
  return streak;
}

Status evaluate() { return evaluate(GlobalReadingStats::load()); }

Status evaluate(const GlobalReadingStats& stats) {
  loadState();
  State& s = state();
  Status status;
  bool dirty = false;

  // Level and XP: one per minute read plus a bonus per finished book.
  const uint32_t xp = stats.totalReadingSeconds / 60 + stats.completedBooks * XP_PER_FINISHED_BOOK;
  levelFromXp(xp, status.level, status.xpIntoLevel, status.xpForNextLevel);
  if (s.lastLevel == 0) {
    s.lastLevel = status.level;
    dirty = true;
  } else if (status.level > s.lastLevel) {
    // Each level-up gives back one hibernation day, up to the maximum.
    s.daysLeft = static_cast<uint8_t>(
        std::min<int>(MAX_HIBERNATION_DAYS, s.daysLeft + static_cast<int>(status.level - s.lastLevel)));
    s.lastLevel = status.level;
    dirty = true;
  }

  ReadingStatsDateTime now;
  ReadingStatsDate readingDay;
  uint32_t today = 0;
  status.hasClock = currentReadingDay(now, readingDay, today);
  if (!status.hasClock) {
    if (dirty) saveState();
    status.hibernationDaysLeft = s.daysLeft;
    return status;
  }

  // Drop hibernated days that can no longer affect any streak.
  if (today > PAUSED_DAY_RETENTION) {
    const auto keepFrom = std::lower_bound(s.pausedDays.begin(), s.pausedDays.end(), today - PAUSED_DAY_RETENTION);
    if (keepFrom != s.pausedDays.begin()) {
      s.pausedDays.erase(s.pausedDays.begin(), keepFrom);
      dirty = true;
    }
  }

  const bool readToday = historyHasDay(stats.readingHistoryAnchorDay, stats.readingHistoryBits, today);
  status.readToday = readToday;
  // Reading on a hibernated day wakes Mochi up; that day and later planned days are given back.
  if (readToday && isPaused(today)) {
    refundPausedFrom(today);
    dirty = true;
  }
  if (dirty) saveState();

  status.streak = stats.currentReadingStreak(&now);
  uint32_t seconds = 0;
  if (DailyReadingStats::secondsFor(today, seconds)) status.minutesToday = seconds / 60;
  status.hibernationDaysLeft = s.daysLeft;
  status.hibernationDaysRemaining = sleepingDaysFrom(today);

  if (status.hibernationDaysRemaining > 0) {
    status.mood = Mood::Hibernating;
  } else if (readToday && (status.streak >= 2 || status.minutesToday >= HAPPY_MINUTES_TODAY)) {
    status.mood = Mood::Happy;
  } else if (readToday || status.streak >= 1) {
    status.mood = Mood::Curious;
  } else {
    status.mood = Mood::Sad;
  }
  switch (status.mood) {
    case Mood::Sad:
      status.energyBars = 1;
      break;
    case Mood::Happy:
      status.energyBars = 3;
      break;
    default:
      status.energyBars = 2;
      break;
  }
  return status;
}

std::string lineOfTheDay(const Status& status) {
  const LineSet set = linesFor(status.mood);
  uint32_t seed = static_cast<uint32_t>(status.mood) * 7u;
  ReadingStatsDateTime now;
  ReadingStatsDate readingDay;
  uint32_t today = 0;
  if (currentReadingDay(now, readingDay, today)) seed += today;
  return I18N.get(set.ids[seed % set.count]);
}

bool hibernate(const uint8_t days) {
  const Status status = evaluate();
  State& s = state();
  ReadingStatsDateTime now;
  ReadingStatsDate readingDay;
  uint32_t today = 0;
  if (!status.hasClock || !currentReadingDay(now, readingDay, today)) {
    LOG_ERR("PET", "Cannot hibernate without the clock");
    return false;
  }
  if (days == 0 || status.hibernationDaysRemaining > 0) return false;
  // Today already counts if it was read, so the break starts tomorrow.
  const uint32_t start = status.readToday ? today + 1 : today;
  uint8_t added = 0;
  for (uint8_t i = 0; i < days; ++i) {
    if (!isPaused(start + i)) ++added;
  }
  if (added > s.daysLeft) return false;
  for (uint8_t i = 0; i < days; ++i) {
    if (!isPaused(start + i)) s.pausedDays.push_back(start + i);
  }
  std::sort(s.pausedDays.begin(), s.pausedDays.end());
  s.daysLeft = static_cast<uint8_t>(s.daysLeft - added);
  s.wokeOn = 0;
  LOG_INF("PET", "Hibernating for %u day(s)", days);
  return saveState();
}

bool wakeUp() {
  loadState();
  ReadingStatsDateTime now;
  ReadingStatsDate readingDay;
  uint32_t today = 0;
  if (!currentReadingDay(now, readingDay, today)) return false;
  // Later planned days come back. Today stays paused so an unread day still can't
  // break the streak, but Mochi is shown awake from now on.
  refundPausedFrom(today + 1);
  state().wokeOn = today;
  LOG_INF("PET", "Woke up");
  return saveState();
}

}  // namespace ReadingPet
