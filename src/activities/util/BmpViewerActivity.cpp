#include "BmpViewerActivity.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include "CrossPointState.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr unsigned long PIN_TOGGLE_MS = 1000;

bool isSleepPreviewPath(const std::string& path) {
  return path == "/.sleep" || path == "/sleep" || path.rfind("/.sleep/", 0) == 0 || path.rfind("/sleep/", 0) == 0;
}
}  // namespace

BmpViewerActivity::BmpViewerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
    : Activity("BmpViewer", renderer, mappedInput), filePath(std::move(path)) {}

void BmpViewerActivity::onEnter() {
  Activity::onEnter();
  // Removed the redundant initial renderer.clearScreen()

  FsFile file;

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  Rect popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  GUI.fillPopupProgress(renderer, popupRect, 20);  // Initial 20% progress
  // 1. Open the file
  if (Storage.openFileForRead("BMP", filePath, file)) {
    Bitmap bitmap(file, true);

    // 2. Parse headers to get dimensions
    if (bitmap.parseHeaders() == BmpReaderError::Ok) {
      int x, y;

      if (bitmap.getWidth() > pageWidth || bitmap.getHeight() > pageHeight) {
        float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
        const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);

        if (ratio > screenRatio) {
          // Wider than screen
          x = 0;
          y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
        } else {
          // Taller than screen
          x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
          y = 0;
        }
      } else {
        // Center small images
        x = (pageWidth - bitmap.getWidth()) / 2;
        y = (pageHeight - bitmap.getHeight()) / 2;
      }

      // 4. Prepare Rendering
      const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
      GUI.fillPopupProgress(renderer, popupRect, 50);

      renderer.clearScreen();
      renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, 0, 0);
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

      if (bitmap.hasGreyscale()) {
        struct BmpGrayCtx {
          Bitmap* bitmap;
          int x, y, maxWidth, maxHeight;
          MappedInputManager::Labels labels;
        };
        BmpGrayCtx grayCtx{&bitmap, x, y, pageWidth, pageHeight, labels};
        renderer.storeBwBuffer();
        renderer.renderGrayscale(
            GfxRenderer::GrayscaleMode::FactoryQuality,
            [](const GfxRenderer& r, const void* raw) {
              const auto* c = static_cast<const BmpGrayCtx*>(raw);
              if (c->bitmap->rewindToData() != BmpReaderError::Ok) {
                LOG_ERR("BMP", "rewindToData failed in grayscale pass");
                GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                                    c->labels.btn4);
                return;
              }
              r.drawBitmap(*c->bitmap, c->x, c->y, c->maxWidth, c->maxHeight, 0, 0);
              GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                                  c->labels.btn4);
            },
            &grayCtx);
        renderer.restoreBwBuffer();
      } else {
        renderer.displayBuffer(HalDisplay::FULL_REFRESH);
      }

    } else {
      // Handle file parsing error
      renderer.clearScreen();
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, "Invalid BMP File");
      const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }

    file.close();
  } else {
    // Handle file open error
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, "Could not open file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  }
}

void BmpViewerActivity::renderPreview() const {
  // Lightweight redraw used to restore the image after a transient popup.
  FsFile file;

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  if (Storage.openFileForRead("BMP", filePath, file)) {
    Bitmap bitmap(file, true);

    if (bitmap.parseHeaders() == BmpReaderError::Ok) {
      int x, y;

      if (bitmap.getWidth() > pageWidth || bitmap.getHeight() > pageHeight) {
        float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
        const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);

        if (ratio > screenRatio) {
          x = 0;
          y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
        } else {
          x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
          y = 0;
        }
      } else {
        x = (pageWidth - bitmap.getWidth()) / 2;
        y = (pageHeight - bitmap.getHeight()) / 2;
      }

      const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");

      renderer.clearScreen();
      renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, 0, 0);
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

      if (bitmap.hasGreyscale()) {
        struct BmpGrayCtx {
          Bitmap* bitmap;
          int x, y, maxWidth, maxHeight;
          MappedInputManager::Labels labels;
        };
        BmpGrayCtx grayCtx{&bitmap, x, y, pageWidth, pageHeight, labels};
        renderer.storeBwBuffer();
        renderer.renderGrayscale(
            GfxRenderer::GrayscaleMode::FactoryQuality,
            [](const GfxRenderer& r, const void* raw) {
              const auto* c = static_cast<const BmpGrayCtx*>(raw);
              if (c->bitmap->rewindToData() != BmpReaderError::Ok) {
                LOG_ERR("BMP", "rewindToData failed in grayscale pass");
                GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                                    c->labels.btn4);
                return;
              }
              r.drawBitmap(*c->bitmap, c->x, c->y, c->maxWidth, c->maxHeight, 0, 0);
              GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                                  c->labels.btn4);
            },
            &grayCtx);
        renderer.restoreBwBuffer();
      } else {
        renderer.displayBuffer(HalDisplay::FULL_REFRESH);
      }

    } else {
      renderer.clearScreen();
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, "Invalid BMP File");
      const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }

    file.close();
  } else {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, "Could not open file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  }
}

void BmpViewerActivity::showConfirmationMessage(const char* message) {
  if (!message || message[0] == '\0') {
    return;
  }

  GUI.drawPopup(renderer, message);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  delay(650);
  renderPreview();
}

void BmpViewerActivity::onExit() {
  Activity::onExit();
  renderer.clearScreen();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void BmpViewerActivity::loop() {
  // Keep CPU awake/polling so 1st click works
  Activity::loop();

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) && mappedInput.getHeldTime() >= PIN_TOGGLE_MS) {
    if (isSleepPreviewPath(filePath)) {
      const char* message = nullptr;
      if (APP_STATE.pinnedSleepImagePath == filePath) {
        LOG_DBG("BMP", "Unpinning sleep image: %s", filePath.c_str());
        APP_STATE.pinnedSleepImagePath.clear();
        message = "Unset sleep image";
      } else {
        LOG_DBG("BMP", "Pinning sleep image: %s", filePath.c_str());
        APP_STATE.pinnedSleepImagePath = filePath;
        message = "Set as sleep image";
      }
      APP_STATE.saveToFile();
      showConfirmationMessage(message);
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
    return;
  }
}
