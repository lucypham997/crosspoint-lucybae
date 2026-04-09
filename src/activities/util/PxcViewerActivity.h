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
  void renderPreview() const;
  void showConfirmationMessage(const char* message);
  std::string filePath;
};
