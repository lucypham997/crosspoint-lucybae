#include "RecentBooksActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/themes/lyra/LyraCarouselTheme.h"
#include "../util/ConfirmationActivity.h"
#include "fontIds.h"

namespace {
constexpr unsigned long GO_HOME_MS = 1000;

void removeRecentBookThumbs(const RecentBook& book) {
  if (book.coverBmpPath.empty()) {
    return;
  }

  const auto removeThumb = [](const std::string& thumbPath) {
    if (!thumbPath.empty() && Storage.exists(thumbPath.c_str())) {
      Storage.remove(thumbPath.c_str());
    }
  };

  const auto theme = static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme);
  if (theme == CrossPointSettings::UI_THEME::LYRA_CAROUSEL) {
    removeThumb(UITheme::getCoverThumbPath(book.coverBmpPath, LyraCarouselTheme::kCenterCoverH));
    removeThumb(UITheme::getCoverThumbPath(book.coverBmpPath, LyraCarouselTheme::kSideCoverH));
  } else {
    const auto& metrics = UITheme::getInstance().getMetrics();
    removeThumb(UITheme::getCoverThumbPath(book.coverBmpPath, metrics.homeCoverHeight));
  }
}
}  // namespace

void RecentBooksActivity::loadRecentBooks() {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(books.size());

  for (const auto& book : books) {
    // Skip if file no longer exists
    if (!Storage.exists(book.path.c_str())) {
      continue;
    }
    recentBooks.push_back(book);
  }
}

void RecentBooksActivity::onEnter() {
  Activity::onEnter();

  // Load data
  loadRecentBooks();

  selectorIndex = 0;
  requestUpdate();
}

void RecentBooksActivity::onExit() {
  Activity::onExit();
  recentBooks.clear();
}

void RecentBooksActivity::loop() {
  const int pageItems = UITheme::getInstance().getNumberOfItemsPerPage(renderer, true, false, true, true);

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!recentBooks.empty() && selectorIndex < static_cast<int>(recentBooks.size())) {
      const RecentBook selectedBook = recentBooks[selectorIndex];
      if (mappedInput.getHeldTime() >= GO_HOME_MS) {
        const std::string deleteBody = selectedBook.title.empty() ? selectedBook.path : selectedBook.title;
        auto handler = [this, selectedBook](const ActivityResult& res) {
          if (res.isCancelled) {
            LOG_DBG("RBA", "Delete cancelled by user");
            return;
          }

          if (!RECENT_BOOKS.removeBook(selectedBook.path)) {
            LOG_ERR("RBA", "Failed to remove recent book entry: %s", selectedBook.path.c_str());
            return;
          }

          removeRecentBookThumbs(selectedBook);
          loadRecentBooks();

          if (recentBooks.empty()) {
            selectorIndex = 0;
          } else if (selectorIndex >= recentBooks.size()) {
            selectorIndex = recentBooks.size() - 1;
          }

          requestUpdate(true);
        };

        startActivityForResult(
            std::make_unique<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE) + std::string("?"),
                                                   deleteBody),
            handler);
      } else {
        LOG_DBG("RBA", "Selected recent book: %s", selectedBook.path.c_str());
        onSelectBook(selectedBook.path);
      }
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
  }

  int listSize = static_cast<int>(recentBooks.size());

  buttonNavigator.onNextRelease([this, listSize] {
    selectorIndex = ButtonNavigator::nextIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onPreviousRelease([this, listSize] {
    selectorIndex = ButtonNavigator::previousIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onNextContinuous([this, listSize, pageItems] {
    selectorIndex = ButtonNavigator::nextPageIndex(static_cast<int>(selectorIndex), listSize, pageItems);
    requestUpdate();
  });

  buttonNavigator.onPreviousContinuous([this, listSize, pageItems] {
    selectorIndex = ButtonNavigator::previousPageIndex(static_cast<int>(selectorIndex), listSize, pageItems);
    requestUpdate();
  });
}

void RecentBooksActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_MENU_RECENT_BOOKS));

  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;

  // Recent tab
  if (recentBooks.empty()) {
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, contentTop + 20, tr(STR_NO_RECENT_BOOKS));
  } else {
    GUI.drawList(
        renderer, Rect{0, contentTop, pageWidth, contentHeight}, recentBooks.size(), selectorIndex,
        [this](int index) { return recentBooks[index].title; }, [this](int index) { return recentBooks[index].author; },
        [this](int index) { return UITheme::getFileIcon(recentBooks[index].path); });
  }

  // Help text
  const auto labels = mappedInput.mapLabels(tr(STR_HOME), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
