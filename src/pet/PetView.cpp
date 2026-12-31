#include "PetView.h"

#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "PetArt.h"
#include "fontIds.h"

namespace PetView {
namespace {

const uint8_t* artFor(const ReadingPet::Mood mood, const bool small) {
  switch (mood) {
    case ReadingPet::Mood::Sad:
      return small ? PetArt::SadSmall : PetArt::Sad;
    case ReadingPet::Mood::Happy:
      return small ? PetArt::HappySmall : PetArt::Happy;
    case ReadingPet::Mood::Hibernating:
      return small ? PetArt::HibernateSmall : PetArt::Hibernate;
    case ReadingPet::Mood::Curious:
    default:
      return small ? PetArt::CuriousSmall : PetArt::Curious;
  }
}

}  // namespace

void drawPet(const GfxRenderer& renderer, const int x, const int y, const ReadingPet::Mood mood, const bool small) {
  const uint8_t* art = artFor(mood, small);
  const int w = small ? PetArt::SMALL_WIDTH : PetArt::WIDTH;
  const int h = small ? PetArt::SMALL_HEIGHT : PetArt::HEIGHT;
  const int stride = (w + 7) / 8;
  for (int py = 0; py < h; ++py) {
    const uint8_t* row = art + py * stride;
    for (int px = 0; px < w; ++px) {
      if (row[px / 8] & (0x80 >> (px % 8))) renderer.drawPixel(x + px, y + py, true);
    }
  }
}

void drawEnergy(const GfxRenderer& renderer, const int x, const int y, const uint8_t bars) {
  constexpr int bodyW = ENERGY_WIDTH - 5;
  renderer.drawRoundedRect(x, y, bodyW, ENERGY_HEIGHT, 2, 4, true);
  renderer.fillRect(x + bodyW, y + ENERGY_HEIGHT / 3, 4, ENERGY_HEIGHT / 3);
  constexpr int inset = 4;
  constexpr int gap = 2;
  const int segW = (bodyW - inset * 2 - gap * 2) / 3;
  for (int i = 0; i < std::min<int>(bars, 3); ++i) {
    renderer.fillRect(x + inset + i * (segW + gap), y + inset, segW, ENERGY_HEIGHT - inset * 2);
  }
}

int drawLevel(const GfxRenderer& renderer, const int x, const int y, const int width,
              const ReadingPet::Status& status) {
  char levelText[24];
  snprintf(levelText, sizeof(levelText), tr(STR_PET_LEVEL_FORMAT), static_cast<unsigned>(status.level));
  const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
  const int pillW = renderer.getTextWidth(UI_10_FONT_ID, levelText, EpdFontFamily::BOLD) + 20;
  const int pillH = lineH + 8;
  renderer.drawRoundedRect(x, y, pillW, pillH, 2, pillH / 2, true);
  renderer.drawText(UI_10_FONT_ID, x + 10, y + 4, levelText, true, EpdFontFamily::BOLD);

  const int barY = y + pillH + 10;
  constexpr int barH = 12;
  renderer.drawRoundedRect(x, barY, width, barH, 2, barH / 2, true);
  const uint32_t total = std::max<uint32_t>(1, status.xpForNextLevel);
  const int filled = static_cast<int>(static_cast<uint64_t>(width - 4) * std::min(status.xpIntoLevel, total) / total);
  if (filled > 0) renderer.fillRoundedRect(x + 2, barY + 2, filled, barH - 4, (barH - 4) / 2, Color::Black);

  char xpText[40];
  snprintf(xpText, sizeof(xpText), tr(STR_PET_XP_FORMAT), static_cast<unsigned long>(status.xpIntoLevel),
           static_cast<unsigned long>(status.xpForNextLevel));
  const int textY = barY + barH + 6;
  renderer.drawText(UI_10_FONT_ID, x, textY, xpText);
  return textY + lineH - y;
}

int drawLine(const GfxRenderer& renderer, const int x, const int y, const int width, const std::string& line,
             const int maxLines) {
  const std::string quoted = "\xE2\x80\x9C" + line + "\xE2\x80\x9D";  // curly quotes
  const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
  const auto lines = renderer.wrappedText(UI_10_FONT_ID, quoted.c_str(), width, maxLines);
  int cy = y;
  for (const auto& l : lines) {
    const int w = renderer.getTextWidth(UI_10_FONT_ID, l.c_str());
    renderer.drawText(UI_10_FONT_ID, x + (width - w) / 2, cy, l.c_str());
    cy += lineH;
  }
  return cy - y;
}

}  // namespace PetView
