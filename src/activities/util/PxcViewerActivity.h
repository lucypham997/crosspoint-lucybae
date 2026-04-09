#pragma once

#include <string>

#include "MappedInputManager.h"
#include "../Activity.h"

class PxcViewerActivity final : public Activity {
 public:
  PxcViewerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string filePath);

  void onEnter() override;
  void onExit() override;
  void loop() override;

 private:
  std::string filePath;
};
