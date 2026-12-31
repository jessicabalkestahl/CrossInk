#include "MochiTheme.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "AppCapabilities.h"
#include "RecentBooksStore.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "components/icons/petIcons.h"
#include "components/icons/streak.h"
#include "fontIds.h"
#include "pet/PetView.h"
#include "pet/ReadingPet.h"

namespace {

constexpr int kCardRadius = 14;
constexpr int kCardPadding = 16;
#if CROSSINK_APP_CAP_TOUCH
constexpr int kTabBarHeight = 76;
#endif

// Draws the book's thumbnail into `cover`, cropping it to fill. Returns false if there is no usable thumbnail.
bool drawThumb(const GfxRenderer& renderer, const RecentBook& book, const Rect& cover) {
  if (book.coverBmpPath.empty()) return false;
  const std::string path = UITheme::getCoverThumbPath(book.coverBmpPath, MochiMetrics::values.homeCoverHeight);
  HalFile file;
  if (!Storage.openFileForRead("HOME", path, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getHeight() > 0) {
    const float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
    const float boxRatio = static_cast<float>(cover.width) / static_cast<float>(cover.height);
    const float cropX = ratio > boxRatio ? 1.0f - boxRatio / ratio : 0.0f;
    drawn = renderer.drawBitmap(bitmap, cover.x, cover.y, cover.width, cover.height, cropX);
  }
  file.close();
  return drawn;
}

#if CROSSINK_APP_CAP_TOUCH
void drawTab(const GfxRenderer& renderer, const Rect& cell, const freeink::Icon& icon, const char* label, int id) {
  constexpr int iconSize = 32;
  const int lineH = renderer.getLineHeight(SMALL_FONT_ID);
  const int contentH = iconSize + 4 + lineH;
  const int top = cell.y + (cell.height - contentH) / 2;
  drawLucideIcon(renderer, icon, cell.x + (cell.width - iconSize) / 2, top);
  const int tw = renderer.getTextWidth(SMALL_FONT_ID, label);
  renderer.drawText(SMALL_FONT_ID, cell.x + (cell.width - tw) / 2, top + iconSize + 4, label);
  TouchRegistry::getInstance().add(cell, id, TouchRegistry::Item);
}
#endif

}  // namespace

void MochiTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                     int /*selectorIndex*/, bool& coverRendered, bool& coverBufferStored,
                                     bool& /*bufferRestored*/, const std::function<bool()>& /*storeCoverBuffer*/,
                                     const BookReadingStats* /*stats*/, const float progressPercent,
                                     const GlobalReadingStats* globalStats, const char* /*currentChapterTitle*/) const {
  // The whole page is redrawn each time; the pet's mood changes independently of the cover.
  coverRendered = false;
  coverBufferStored = false;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int pad = metrics.contentSidePadding;
  const int left = rect.x + pad;
  const int width = rect.width - 2 * pad;
#if CROSSINK_APP_CAP_TOUCH
  const int reservedBottom = gpio.hasTouch() ? kTabBarHeight : metrics.buttonHintsHeight;
#else
  const int reservedBottom = metrics.buttonHintsHeight;
#endif
  const int bottom = safe.y + safe.height - reservedBottom;
  const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
  int y = rect.y + 4;

  // --- Pet panel: pet on the left, streak and level on the right ---
  const ReadingPet::Status status = globalStats ? ReadingPet::evaluate(*globalStats) : ReadingPet::evaluate();
  constexpr int kColumnGap = 20;
  constexpr int kMinColumnWidth = 190;
  // Full-size art only when the stats column still gets enough room beside it.
  const bool smallArt = width - PetView::ART_WIDTH - kColumnGap < kMinColumnWidth;
  const int artW = smallArt ? PetView::SMALL_ART_WIDTH : PetView::ART_WIDTH;
  const int artH = smallArt ? PetView::SMALL_ART_HEIGHT : PetView::ART_HEIGHT;
  const int colX = left + artW + kColumnGap;
  const int colW = left + width - colX;

  // Measure the column first so the panel is as tall as its taller side.
  const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
  const int streakBlockH = lineH + titleH;
  const int levelBlockH = (lineH + 8) + 10 + 12 + 6 + lineH;  // pill, gap, bar, gap, XP text
  const int colH = streakBlockH + 14 + 1 + 14 + levelBlockH;
  const int panelH = std::max(artH, colH);

  PetView::drawPet(renderer, left, y + (panelH - artH) / 2, status.mood, smallArt);
  TouchRegistry::getInstance().add(Rect{left, y, artW, panelH}, NAV_PET, TouchRegistry::Item);
  renderer.drawLine(colX - kColumnGap / 2, y + 6, colX - kColumnGap / 2, y + panelH - 6);

  int cy = y + (panelH - colH) / 2;
  constexpr int kStreakIcon = 24;  // StreakIcon's native size
  renderer.drawIcon(StreakIcon, colX, cy + (streakBlockH - kStreakIcon) / 2, kStreakIcon, kStreakIcon);
  const int textX = colX + kStreakIcon + 10;
  renderer.drawText(UI_10_FONT_ID, textX, cy, tr(STR_PET_STREAK));
  char days[24];
  snprintf(days, sizeof(days), tr(STR_PET_DAYS_FORMAT), static_cast<unsigned>(status.streak));
  renderer.drawText(UI_12_FONT_ID, textX, cy + lineH, days, true, EpdFontFamily::BOLD);
  cy += streakBlockH + 14;
  renderer.drawLine(colX, cy, colX + colW, cy);
  cy += 15;
  PetView::drawLevel(renderer, colX, cy, colW, status);
  if (status.mood != ReadingPet::Mood::Hibernating) {
    // Energy sits on the level row, right-aligned, clear of the pet drawing.
    PetView::drawEnergy(renderer, colX + colW - PetView::ENERGY_WIDTH, cy + (lineH + 8 - PetView::ENERGY_HEIGHT) / 2,
                        status.energyBars);
  }
  y += panelH + 10;

  // Line of the day under the pet.
  if (status.hasClock) {
    y += PetView::drawLine(renderer, left, y, width, ReadingPet::lineOfTheDay(status), 2);
  }
  y += 12;

  // --- Current book card: as large as the cover allows, within the space left ---
  const int cardH = std::min(MochiMetrics::values.homeCoverHeight + kCardPadding * 2, std::max(0, bottom - y - 12));
  if (cardH > 60) {
    const Rect card{left, y, width, cardH};
    renderer.drawRoundedRect(card.x, card.y, card.width, card.height, 2, kCardRadius, true);
    if (recentBooks.empty()) {
      renderer.drawCenteredText(UI_10_FONT_ID, card.y + (card.height - lineH) / 2, tr(STR_NO_RECENT_BOOKS));
    } else {
      const RecentBook& book = recentBooks[0];
      const int coverH = card.height - kCardPadding * 2;
      const Rect cover{card.x + kCardPadding, card.y + kCardPadding, coverH * 3 / 5, coverH};
      if (!drawThumb(renderer, book, cover)) {
        renderer.fillRect(cover.x, cover.y + cover.height / 3, cover.width, cover.height * 2 / 3, true);
      }
      renderer.drawRect(cover.x, cover.y, cover.width, cover.height, true);

      const int cardTextX = cover.x + cover.width + kCardPadding * 2;
      const int textW = card.x + card.width - kCardPadding - cardTextX;
      renderer.drawLine(cardTextX - kCardPadding, cover.y, cardTextX - kCardPadding, cover.y + cover.height);
      int ty = cover.y + 2;
      renderer.drawText(SMALL_FONT_ID, cardTextX, ty, tr(STR_CONTINUE_READING));
      ty += renderer.getLineHeight(SMALL_FONT_ID) + 8;
      const int cardTitleH = renderer.getLineHeight(UI_12_FONT_ID);
      const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), textW, 3, EpdFontFamily::BOLD);
      for (const auto& l : titleLines) {
        renderer.drawText(UI_12_FONT_ID, cardTextX, ty, l.c_str(), true, EpdFontFamily::BOLD);
        ty += cardTitleH;
      }
      if (!book.author.empty()) {
        ty += 4;
        const std::string author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textW);
        renderer.drawText(UI_10_FONT_ID, cardTextX, ty, author.c_str());
      }
      if (progressPercent >= 0.0f) {
        char pct[12];
        snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(progressPercent + 0.5f));
        const int pctW = renderer.getTextWidth(UI_10_FONT_ID, pct, EpdFontFamily::BOLD);
        constexpr int barH = 12;
        const int barY = cover.y + cover.height - barH - 4;
        const int barW = textW - pctW - 12;
        renderer.drawRoundedRect(cardTextX, barY, barW, barH, 2, barH / 2, true);
        const int filled = static_cast<int>((barW - 4) * std::min(progressPercent, 100.0f) / 100.0f);
        if (filled > 0)
          renderer.fillRoundedRect(cardTextX + 2, barY + 2, filled, barH - 4, (barH - 4) / 2, Color::Black);
        renderer.drawText(UI_10_FONT_ID, cardTextX + barW + 12, barY + (barH - lineH) / 2, pct, true,
                          EpdFontFamily::BOLD);
      }
      TouchRegistry::getInstance().add(card, 0, TouchRegistry::Cover);
    }
  }

  // --- Tab bar (touch readers; button readers use the front-button hints) ---
#if CROSSINK_APP_CAP_TOUCH
  if (gpio.hasTouch()) {
    const int barTop = safe.y + safe.height - kTabBarHeight;
    renderer.drawLine(safe.x + pad, barTop, safe.x + safe.width - pad, barTop);
    const int cellW = safe.width / 3;
    drawTab(renderer, Rect{safe.x, barTop + 1, cellW, kTabBarHeight - 1}, icon_landmark_32, tr(STR_LIBRARY),
            NAV_LIBRARY);
    drawTab(renderer, Rect{safe.x + cellW, barTop + 1, cellW, kTabBarHeight - 1}, icon_paw_print_32, tr(STR_PET),
            NAV_PET);
    drawTab(renderer, Rect{safe.x + cellW * 2, barTop + 1, safe.width - cellW * 2, kTabBarHeight - 1},
            icon_lyra_settings_32, tr(STR_SETTINGS_SHORT), NAV_SETTINGS);
  }
#endif
}
