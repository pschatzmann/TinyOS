#pragma once
#include <functional>
#include <string>
#include <vector>

#include "TinyOS/Core/Application.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief The menu of the viewer apps (media, images): a menu button for the
 * app bar with "Open" (a file dialog with the files of the app's types), an
 * optional "About" (setAbout()) and "Exit".
 *
 *   menu_.begin(context(), screen(), theme(), width(), height(), ".mp3,.wav");
 *   menu_.onOpen = [this](const std::string& path) { play(path); };
 *   bar_.trailing = &menu_.button(bar_);
 *   // tick():   menu_.poll();     (runs onOpen outside of the dialog's callback)
 *   // onBack(): if (menu_.onBack()) return true;
 */
class FileMenu {
 public:
  /// Called with the chosen file (from poll()).
  std::function<void(const std::string& path)> onOpen;
  /// Called before the menu is shown (e.g. to pause a video).
  std::function<void()> onShow;

  void begin(AppContext& context, tinymd::Screen<RGB>& screen, const Theme& theme, int32_t width, int32_t height,
             const char* extensions) {
    context_ = &context;
    screen_ = &screen;
    theme_ = theme;
    width_ = width;
    height_ = height;
    extensions_ = extensions != nullptr ? extensions : "";
    buildMenu();
  }

  /// Adds "About" to the menu: a dialog with the title and the text (e.g. the
  /// supported file types; lines separated by '\n'). Call after begin().
  void setAbout(const std::string& title, const std::string& text) {
    aboutTitle_ = title;
    aboutText_ = text;
    buildMenu();
  }

  /// The menu button for the right of the app bar.
  tinymd::IconButton<RGB>& button(const tinymd::AppBar<RGB>& bar) {
    button_ = tinymd::IconButton<RGB>(bar.trailingRect(), tinymd::drawMenu<RGB>);
    button_.onClick = [this]() { show(); };
    return button_;
  }

  /// The folder that the open dialog starts in.
  void setFolder(const std::string& folder) { folder_ = folder.empty() ? "/" : folder; }

  void show() {
    if (onShow) onShow();
    screen_->presentDialog(menu_);
  }

  /// Call from tick(): opens the chosen file. True if a file was opened.
  bool poll() {
    if (pending_.empty()) return false;
    const std::string p = pending_;
    pending_.clear();
    folder_ = path::parent(p);
    if (onOpen) onOpen(p);
    return true;
  }

  /// Shows the About dialog (see setAbout()).
  void showAbout() {
    const int32_t h = height_ - 32 < 300 ? height_ - 32 : 300;
    about_ = tinymd::Dialog<RGB>(tinymd::Bounds(16, (height_ - h) / 2, width_ - 32, h), aboutTitle_.c_str(),
                                 aboutText_.c_str());
    aboutOk_ = tinymd::Button<RGB>(about_.actionRect(0, 1), "OK");
    aboutOk_.onClick = [this]() { screen_->dismissDialog(); };
    about_.addAction(aboutOk_);
    screen_->presentDialog(about_);
  }

  /// Call from onBack(): closes the menu or the dialog. True if it did.
  bool onBack() {
    if (screen_ == nullptr || !screen_->isDialogPresented()) return false;
    screen_->dismissDialog();
    return true;
  }

 private:
  static constexpr int32_t kItemHeight = 44;
  AppContext* context_ = nullptr;
  tinymd::Screen<RGB>* screen_ = nullptr;
  Theme theme_;
  int32_t width_ = 0, height_ = 0;
  std::string extensions_, folder_ = "/", pending_;
  tinymd::IconButton<RGB> button_;
  tinymd::Menu<RGB> menu_;
  tinymd::ListItem<RGB> openItem_, aboutItem_, exitItem_;
  tinymd::FileDialog<RGB> dialog_;
  std::string aboutTitle_, aboutText_;
  tinymd::Dialog<RGB> about_;
  tinymd::Button<RGB> aboutOk_;

  /// Open, About (if set) and Exit.
  void buildMenu() {
    const bool about = !aboutText_.empty();
    const int items = about ? 3 : 2;
    const int32_t menuW = 160;
    menu_ = tinymd::Menu<RGB>(tinymd::Bounds(width_ - menuW - 4, AppStyle::kBarHeight, menuW, items * kItemHeight));
    menu_.onOutsideTap = [this]() { screen_->dismissDialog(); };
    int row = 0;
    openItem_ = tinymd::ListItem<RGB>(menu_.itemRect(row++, kItemHeight), "Open", icons::folder);
    openItem_.onClick = [this]() {
      screen_->dismissDialog();
      showOpenDialog();
    };
    menu_.addItem(openItem_);
    if (about) {
      aboutItem_ = tinymd::ListItem<RGB>(menu_.itemRect(row++, kItemHeight), "About", icons::settings);
      aboutItem_.onClick = [this]() {
        screen_->dismissDialog();
        showAbout();
      };
      menu_.addItem(aboutItem_);
    }
    exitItem_ = tinymd::ListItem<RGB>(menu_.itemRect(row++, kItemHeight), "Exit", tinymd::drawClose<RGB>);
    exitItem_.onClick = [this]() {
      screen_->dismissDialog();
      context_->finish();
    };
    menu_.addItem(exitItem_);
  }

  void showOpenDialog() {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr) return;
    dialog_.listDirectory = [this](const std::string& dir) {
      std::vector<tinymd::FileEntry> result;
      FileSystem* storage = context_->fileSystem();
      if (storage == nullptr) return result;
      for (const FileInfo& e : storage->listSorted(dir)) result.push_back(tinymd::FileEntry{e.name, e.isDirectory});
      return result;
    };
    // opened in poll(): the dialog is still running the callback of its row
    dialog_.onSelect = [this](const std::string& p) {
      screen_->dismissDialog();
      pending_ = p;
    };
    dialog_.onCancel = [this]() { screen_->dismissDialog(); };
    dialog_.setTheme(theme_);
    dialog_.open(tinymd::Bounds(8, 8, width_ - 16, height_ - 16), "Open", folder_, extensions_);
    screen_->presentDialog(dialog_.panel());
  }
};

}  // namespace tinyos
