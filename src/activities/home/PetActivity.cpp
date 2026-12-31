#include "PetActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/icons/streak.h"
#include "fontIds.h"
#include "pet/PetView.h"

namespace {

StrId moodLabel(const ReadingPet::Mood mood) {
  switch (mood) {
    case ReadingPet::Mood::Sad:
      return StrId::STR_PET_MOOD_SAD;
    case ReadingPet::Mood::Happy:
      return StrId::STR_PET_MOOD_HAPPY;
    case ReadingPet::Mood::Hibernating:
      return StrId::STR_PET_MOOD_HIBERNATING;
    case ReadingPet::Mood::Curious:
    default:
      return StrId::STR_PET_MOOD_CURIOUS;
  }
}

}  // namespace

void PetActivity::onEnter() {
  Activity::onEnter();
  refresh();
  requestUpdate();
}

void PetActivity::refresh() {
  status = ReadingPet::evaluate();
  line = ReadingPet::lineOfTheDay(status);
  actionCount = 0;
  if (!status.hasClock) {
    selected = 0;
    return;
  }
  if (status.mood == ReadingPet::Mood::Hibernating) {
    actions[actionCount++] = Action::WakeUp;
  } else {
    const uint8_t maxDays = std::min<uint8_t>(status.hibernationDaysLeft, ReadingPet::MAX_HIBERNATION_DAYS);
    for (uint8_t d = 1; d <= maxDays && actionCount < MAX_ACTIONS; ++d) {
      actions[actionCount++] = static_cast<Action>(d - 1);
    }
  }
  if (selected >= actionCount) selected = 0;
}

void PetActivity::runAction(const Action action) {
  bool ok = false;
  switch (action) {
    case Action::Hibernate1:
    case Action::Hibernate2:
    case Action::Hibernate3:
      ok = ReadingPet::hibernate(static_cast<uint8_t>(static_cast<uint8_t>(action) + 1));
      break;
    case Action::WakeUp:
      ok = ReadingPet::wakeUp();
      break;
  }
  if (!ok) LOG_ERR("PET", "Pet action %u failed", static_cast<unsigned>(action));
  refresh();
  requestUpdate();
}

void PetActivity::loop() {
  using Button = MappedInputManager::Button;
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) || mappedInput.wasReleased(Button::Back) ||
      mappedInput.wasHomeGesture()) {
    finish();
    return;
  }
  if (mappedInput.hasTouchHardware()) {
    for (uint8_t i = 0; i < actionCount; ++i) {
      const Rect& r = actionRects[i];
      if (mappedInput.wasTapInRect(r.x, r.y, r.width, r.height)) {
        selected = i;
        runAction(actions[i]);
        return;
      }
    }
  }
  if (actionCount == 0) return;
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::Right) ||
      mappedInput.wasReleased(Button::PageForward)) {
    selected = static_cast<uint8_t>((selected + 1) % actionCount);
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Left) ||
             mappedInput.wasReleased(Button::PageBack)) {
    selected = static_cast<uint8_t>((selected + actionCount - 1) % actionCount);
    requestUpdate();
  } else if (mappedInput.wasReleased(Button::Confirm)) {
    runAction(actions[selected]);
  }
}

void PetActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const bool touch = mappedInput.hasTouchHardware();
  const char* title = ReadingPet::name();

  int y = 0;
  if (touch) {
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    TouchHeaderBackButton::draw(renderer, header, title, false);
    y = header.y + header.height;
  } else {
    const Rect header = UITheme::getHeaderRect(renderer, metrics.headerHeight);
    GUI.drawHeader(renderer, header, title);
    y = header.y + header.height;
  }

  const int pad = metrics.contentSidePadding;
  const int left = safe.x + pad;
  const int width = safe.width - 2 * pad;
  const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
  y += metrics.verticalSpacing;

  // Pet with its energy meter, centred.
  const int artX = safe.x + (safe.width - PetView::ART_WIDTH) / 2;
  PetView::drawPet(renderer, artX, y, status.mood);
  y += PetView::ART_HEIGHT + 8;

  // Mood with its energy meter beside it, then the line of the day.
  const char* mood = I18N.get(moodLabel(status.mood));
  const int moodH = renderer.getLineHeight(UI_12_FONT_ID);
  const bool showEnergy = status.mood != ReadingPet::Mood::Hibernating;
  const int moodW = renderer.getTextWidth(UI_12_FONT_ID, mood, EpdFontFamily::BOLD);
  const int rowW = moodW + (showEnergy ? 12 + PetView::ENERGY_WIDTH : 0);
  const int moodX = safe.x + (safe.width - rowW) / 2;
  renderer.drawText(UI_12_FONT_ID, moodX, y, mood, true, EpdFontFamily::BOLD);
  if (showEnergy) {
    PetView::drawEnergy(renderer, moodX + moodW + 12, y + (moodH - PetView::ENERGY_HEIGHT) / 2, status.energyBars);
  }
  y += moodH + 4;
  if (status.hasClock) {
    y += PetView::drawLine(renderer, left, y, width, line, 2) + 12;
  } else {
    const auto lines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_PET_NEEDS_CLOCK), width, 2);
    for (const auto& l : lines) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, l.c_str());
      y += lineH;
    }
    y += 12;
  }

  // Level and XP on the left, streak on the right.
  const int colGap = 24;
  const int colW = (width - colGap) / 2;
  const int levelH = PetView::drawLevel(renderer, left, y, colW, status);
  const int streakX = left + colW + colGap;
  renderer.drawLine(streakX - colGap / 2, y, streakX - colGap / 2, y + levelH);
  constexpr int iconSize = 24;  // StreakIcon's native size
  renderer.drawIcon(StreakIcon, streakX, y + 8, iconSize, iconSize);
  renderer.drawText(UI_10_FONT_ID, streakX + iconSize + 10, y, tr(STR_PET_STREAK));
  char days[24];
  snprintf(days, sizeof(days), tr(STR_PET_DAYS_FORMAT), static_cast<unsigned>(status.streak));
  renderer.drawText(UI_12_FONT_ID, streakX + iconSize + 10, y + lineH, days, true, EpdFontFamily::BOLD);
  y += levelH + 18;

  // Hibernation.
  renderer.drawLine(left, y, left + width, y);
  y += 12;
  char left_[48];
  if (status.mood == ReadingPet::Mood::Hibernating) {
    snprintf(left_, sizeof(left_), tr(STR_PET_SLEEPING_FORMAT), static_cast<unsigned>(status.hibernationDaysRemaining));
  } else {
    snprintf(left_, sizeof(left_), tr(STR_PET_HIBERNATION_LEFT_FORMAT),
             static_cast<unsigned>(status.hibernationDaysLeft),
             static_cast<unsigned>(ReadingPet::MAX_HIBERNATION_DAYS));
  }
  renderer.drawText(UI_10_FONT_ID, left, y, left_, true, EpdFontFamily::BOLD);
  y += lineH + 4;
  if (status.hasClock && status.mood != ReadingPet::Mood::Hibernating) {
    const char* hint = status.hibernationDaysLeft > 0 ? tr(STR_PET_HIBERNATE_HINT) : tr(STR_PET_NO_HIBERNATION_LEFT);
    const auto lines = renderer.wrappedText(SMALL_FONT_ID, hint, width, 3);
    for (const auto& l : lines) {
      renderer.drawText(SMALL_FONT_ID, left, y, l.c_str());
      y += renderer.getLineHeight(SMALL_FONT_ID);
    }
    y += 8;
  }

  // Action buttons: one row, equal widths.
  if (actionCount > 0) {
    const int btnGap = 12;
    const int btnH = lineH + 20;
    const int btnW = (width - btnGap * (actionCount - 1)) / actionCount;
    for (uint8_t i = 0; i < actionCount; ++i) {
      const Rect r{left + i * (btnW + btnGap), y, btnW, btnH};
      actionRects[i] = r;
      char label[40];
      if (actions[i] == Action::WakeUp) {
        snprintf(label, sizeof(label), "%s", tr(STR_PET_WAKE_UP));
      } else {
        const unsigned d = static_cast<unsigned>(static_cast<uint8_t>(actions[i]) + 1);
        if (d == 1)
          snprintf(label, sizeof(label), "%s", tr(STR_PET_ONE_DAY));
        else
          snprintf(label, sizeof(label), tr(STR_PET_DAYS_FORMAT), d);
      }
      const bool focused = !touch && i == selected;
      if (focused) {
        renderer.fillRoundedRect(r.x, r.y, r.width, r.height, 10, Color::Black);
      } else {
        renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 2, 10, true);
      }
      const std::string fitted = renderer.truncatedText(UI_10_FONT_ID, label, r.width - 12);
      const int tw = renderer.getTextWidth(UI_10_FONT_ID, fitted.c_str());
      renderer.drawText(UI_10_FONT_ID, r.x + (r.width - tw) / 2, r.y + (r.height - lineH) / 2, fitted.c_str(),
                        !focused);
    }
  }

  if (!touch) {
    const auto labels =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), actionCount > 0 ? tr(STR_SELECT) : "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
