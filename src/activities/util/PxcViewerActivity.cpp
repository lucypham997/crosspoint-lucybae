#include "PxcViewerActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include "CrossPointState.h"
#include "Epub/converters/DirectPixelWriter.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr unsigned long PIN_TOGGLE_MS = 1000;

bool isSleepPreviewPath(const std::string& path) {
  return path == "/.sleep" || path == "/sleep" || path.rfind("/.sleep/", 0) == 0 || path.rfind("/sleep/", 0) == 0;
}
}  // namespace

PxcViewerActivity::PxcViewerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
    : Activity("PxcViewer", renderer, mappedInput), filePath(std::move(path)) {}

void PxcViewerActivity::onEnter() {
  Activity::onEnter();

  const int screenWidth = renderer.getScreenWidth();
  const int screenHeight = renderer.getScreenHeight();
  Rect popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  GUI.fillPopupProgress(renderer, popupRect, 20);

  FsFile file;
  if (!Storage.openFileForRead("PXC", filePath, file)) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "Could not open file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  uint16_t pxcWidth, pxcHeight;
  if (file.read(&pxcWidth, 2) != 2 || file.read(&pxcHeight, 2) != 2) {
    LOG_ERR("PXC", "Header read failed: %s", filePath.c_str());
    file.close();
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "Invalid PXC file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  if (abs(pxcWidth - screenWidth) > 1 || abs(pxcHeight - screenHeight) > 1) {
    LOG_ERR("PXC", "PXC size %dx%d does not match screen %dx%d", pxcWidth, pxcHeight, screenWidth, screenHeight);
    file.close();
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "PXC size mismatch");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  const uint32_t dataOffset = file.position();
  GUI.fillPopupProgress(renderer, popupRect, 50);

  struct PxcCtx {
    FsFile* file;
    uint32_t dataOffset;
    int width, height;
    MappedInputManager::Labels labels;
  };
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  PxcCtx ctx{&file, dataOffset, pxcWidth, pxcHeight, labels};

  renderer.renderGrayscale(
      GfxRenderer::GrayscaleMode::FactoryQuality,
      [](const GfxRenderer& r, const void* raw) {
        const auto* c = static_cast<const PxcCtx*>(raw);
        c->file->seek(c->dataOffset);

        const int bytesPerRow = (c->width + 3) / 4;
        uint8_t* rowBuf = static_cast<uint8_t*>(malloc(bytesPerRow));
        if (!rowBuf) {
          LOG_ERR("PXC", "malloc failed for rowBuf (%d bytes, %dx%d)", bytesPerRow, c->width, c->height);
          return;
        }

        DirectPixelWriter pw;
        pw.init(r);

        for (int row = 0; row < c->height; row++) {
          if (c->file->read(rowBuf, bytesPerRow) != bytesPerRow) break;
          pw.beginRow(row);
          for (int col = 0; col < c->width; col++) {
            const uint8_t pv = (rowBuf[col >> 2] >> (6 - (col & 3) * 2)) & 0x03;
            pw.writePixel(col, pv);
          }
        }
        free(rowBuf);

        GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                            c->labels.btn4);
      },
      &ctx);

  file.close();
  renderer.clearScreen();
  renderer.cleanupGrayscaleWithFrameBuffer();
}

void PxcViewerActivity::renderPreview() const {
  // Lightweight redraw used to restore the image after a transient popup.
  const int screenWidth = renderer.getScreenWidth();
  const int screenHeight = renderer.getScreenHeight();

  FsFile file;
  if (!Storage.openFileForRead("PXC", filePath, file)) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "Could not open file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  uint16_t pxcWidth, pxcHeight;
  if (file.read(&pxcWidth, 2) != 2 || file.read(&pxcHeight, 2) != 2) {
    LOG_ERR("PXC", "Header read failed: %s", filePath.c_str());
    file.close();
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "Invalid PXC file");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  if (abs(pxcWidth - screenWidth) > 1 || abs(pxcHeight - screenHeight) > 1) {
    LOG_ERR("PXC", "PXC size %dx%d does not match screen %dx%d", pxcWidth, pxcHeight, screenWidth, screenHeight);
    file.close();
    renderer.clearScreen();
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, "PXC size mismatch");
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    return;
  }

  const uint32_t dataOffset = file.position();

  struct PxcCtx {
    FsFile* file;
    uint32_t dataOffset;
    int width, height;
    MappedInputManager::Labels labels;
  };
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  PxcCtx ctx{&file, dataOffset, pxcWidth, pxcHeight, labels};

  renderer.renderGrayscale(
      GfxRenderer::GrayscaleMode::FactoryQuality,
      [](const GfxRenderer& r, const void* raw) {
        const auto* c = static_cast<const PxcCtx*>(raw);
        c->file->seek(c->dataOffset);

        const int bytesPerRow = (c->width + 3) / 4;
        uint8_t* rowBuf = static_cast<uint8_t*>(malloc(bytesPerRow));
        if (!rowBuf) {
          LOG_ERR("PXC", "malloc failed for rowBuf (%d bytes, %dx%d)", bytesPerRow, c->width, c->height);
          return;
        }

        DirectPixelWriter pw;
        pw.init(r);

        for (int row = 0; row < c->height; row++) {
          if (c->file->read(rowBuf, bytesPerRow) != bytesPerRow) break;
          pw.beginRow(row);
          for (int col = 0; col < c->width; col++) {
            const uint8_t pv = (rowBuf[col >> 2] >> (6 - (col & 3) * 2)) & 0x03;
            pw.writePixel(col, pv);
          }
        }
        free(rowBuf);

        GUI.drawButtonHints(const_cast<GfxRenderer&>(r), c->labels.btn1, c->labels.btn2, c->labels.btn3,
                            c->labels.btn4);
      },
      &ctx);

  file.close();
  renderer.clearScreen();
  renderer.cleanupGrayscaleWithFrameBuffer();
}

void PxcViewerActivity::showConfirmationMessage(const char* message) {
  if (!message || message[0] == '\0') {
    return;
  }

  GUI.drawPopup(renderer, message);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  delay(650);
  renderPreview();
}

void PxcViewerActivity::onExit() {
  Activity::onExit();
  renderer.clearScreen();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void PxcViewerActivity::loop() {
  Activity::loop();

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) && mappedInput.getHeldTime() >= PIN_TOGGLE_MS) {
    if (isSleepPreviewPath(filePath)) {
      const char* message = nullptr;
      if (APP_STATE.pinnedSleepImagePath == filePath) {
        LOG_DBG("PXC", "Unpinning sleep image: %s", filePath.c_str());
        APP_STATE.pinnedSleepImagePath.clear();
        message = "Unset sleep image";
      } else {
        LOG_DBG("PXC", "Pinning sleep image: %s", filePath.c_str());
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
