#pragma once

#include <array>
#include <string>

#include "../Activity.h"
#include "components/themes/BaseTheme.h"
#include "pet/ReadingPet.h"

// The reading pet's own screen: mood, level, streak and hibernation controls.
class PetActivity final : public Activity {
 public:
  explicit PetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Pet", renderer, mappedInput) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Action : uint8_t { Hibernate1, Hibernate2, Hibernate3, WakeUp };
  static constexpr size_t MAX_ACTIONS = 3;

  ReadingPet::Status status;
  std::string line;
  std::array<Action, MAX_ACTIONS> actions{};
  std::array<Rect, MAX_ACTIONS> actionRects{};
  uint8_t actionCount = 0;
  uint8_t selected = 0;

  void refresh();
  void runAction(Action action);
};
