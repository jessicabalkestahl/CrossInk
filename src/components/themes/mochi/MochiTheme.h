#pragma once

#include "components/themes/dashboard/DashboardTheme.h"

// Mochi: a minimal Home built around the reading pet. The pet panel sits on
// top, the current book below it, and touch readers get a Library / Pet /
// Settings tab bar. Navigation reuses the Minimal/Dashboard home slots, with
// slot 0 opening the Pet screen instead of the menu.
namespace MochiMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = DashboardMetrics::values;
  v.homeTopPadding = 50;
  v.homeCoverHeight = 290;  // Book card thumbnail height.
  v.homeCoverTileHeight = 690;
  v.homeRecentBooksCount = 1;
  v.homeContinueReadingInMenu = false;
  return v;
}
constexpr ThemeMetrics values = makeValues();
}  // namespace MochiMetrics

class MochiTheme : public DashboardTheme {
 public:
  // Touch slots used by the tab bar, matching HomeActivity's minimal-home nav indexes.
  static constexpr int NAV_PET = 0;
  static constexpr int NAV_LIBRARY = 1;
  static constexpr int NAV_SETTINGS = 2;

  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
};
