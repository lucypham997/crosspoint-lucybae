#pragma once
#include <string>

#include "../Activity.h"

class Bitmap;

class SleepActivity final : public Activity {
 public:
  explicit SleepActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Sleep", renderer, mappedInput) {}
  void onEnter() override;

 private:
  bool renderSleepImage(const std::string& path) const;
  void renderDefaultSleepScreen() const;
  void renderCustomSleepScreen() const;
  void renderCoverSleepScreen() const;
  bool renderBitmapSleepScreen(const Bitmap& bitmap) const;
  bool renderPxcSleepScreen(const std::string& path) const;
  void renderBlankSleepScreen() const;
};
