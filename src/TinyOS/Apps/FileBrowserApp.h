#pragma once
#include <deque>
#include <string>
#include <vector>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief Browses the folders of the storage and opens files with the app
 * that is registered for their type (TinyOS::open()).
 *
 * - Tap a folder to open it; the arrow in the app bar (or back) goes up.
 * - Tap a file to open it. Each row shows the size and the app that opens it.
 * - Delete: long press a file or folder to select it, tap more rows to
 *   select them too; the bin in the app bar deletes them (after asking;
 *   folders with all their content). The cross or back ends the selection.
 * - The + button creates a new text document in the folder (if an app that
 *   handles ".txt" is registered).
 *
 * The icon of a file is chosen by its type; register more with
 * FileBrowserApp::setTypeIcon(".wav", myIcon).
 */
class FileBrowserApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Files";

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<FileBrowserApp>(name, icons::folder).setColor(0xFB8C00);
  }

  /// The icon of files with the extensions (comma separated) in the list.
  static void setTypeIcon(const char* extensions, IconPainter icon) {
    typeIcons().insert(typeIcons().begin(), std::make_pair(std::string(extensions), icon));
  }

  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (selecting_) {
      clearSelection();
      return true;
    }
    if (dir_ != "/") {
      requestFolder(path::parent(dir_));
      return true;
    }
    return false;
  }

  void saveState(Intent& intent) override { intent = Intent(kActionMain, dir_); }

  /// The folder that is shown.
  const std::string& folder() const { return dir_; }
  /// Number of entries in the list.
  size_t entryCount() const { return entries_.size(); }

  /// Selects (or deselects) the entry with the name for deleting.
  bool select(const std::string& name, bool selected = true) {
    for (size_t i = 0; i < entries_.size(); ++i) {
      if (entries_[i].name == name) {
        setSelected(i, selected);
        return true;
      }
    }
    return false;
  }
  /// Number of selected entries.
  size_t selectedCount() const {
    size_t n = 0;
    for (bool b : selected_) n += b ? 1 : 0;
    return n;
  }
  /// True while entries are selected (the app bar shows the bin).
  bool isSelecting() const { return selecting_; }

  /// Deletes the selected entries without asking (folders with their content).
  /// Returns the number of entries that were deleted.
  size_t deleteSelected() {
    FileSystem* fs = fileSystem();
    size_t deleted = 0, failed = 0;
    for (size_t i = 0; fs != nullptr && i < entries_.size(); ++i) {
      if (!selected_[i]) continue;
      if (fs->removeAll(path::join(dir_, entries_[i].name))) {
        ++deleted;
      } else {
        ++failed;
      }
    }
    if (failed > 0) snackbar_.show((std::to_string(failed) + " could not be deleted").c_str());
    clearSelection();
    requestFolder(dir_);  // the list is rebuilt in tick()
    return deleted;
  }

 protected:
  void build(const Intent& intent) override {
    const int32_t w = width(), h = height();
    bar_ = AppStyle::appBar(w, "Files", theme());
    upButton_ = tinymd::IconButton<RGB>(bar_.leadingRect(), icons::arrowBack);
    upButton_.onClick = [this]() { requestFolder(path::parent(dir_)); };
    bar_.leading = &upButton_;
    cancelSelection_ = tinymd::IconButton<RGB>(bar_.leadingRect(), tinymd::drawClose<RGB>);
    cancelSelection_.onClick = [this]() { clearSelection(); };
    trash_ = tinymd::IconButton<RGB>(bar_.trailingRect(), icons::trash);
    trash_.onClick = [this]() { askToDelete(); };
    fab_ = tinymd::FloatingActionButton<RGB>(tinymd::Bounds(w - 72, h - 72, 56, 56), tinymd::drawPlus<RGB>);
    fab_.onClick = [this]() { context().launch(newDocumentApp(), Intent::create(dir_)); };
    snackbar_ = tinymd::Snackbar<RGB>(tinymd::Bounds(8, h - 56, w - 16, 48));
    list_ = tinymd::Container<RGB>(tinymd::Bounds(0, kBarHeight, w, h - kBarHeight));
    list_.onLongPress = [this](int32_t x, int32_t y) { return onLongPress(x, y); };
    screen().addWidget(list_);
    screen().addFixedWidget(bar_);
    screen().addFixedWidget(fab_);
    screen().addFixedWidget(snackbar_);

    std::string start = intent.path.empty() ? "/" : intent.path;
    FileSystem* fs = fileSystem();
    if (fs != nullptr && !fs->isDirectory(start)) start = "/";
    show(start);
  }

  bool tick(uint32_t) override {
    if (pending_.empty()) return false;
    const std::string dir = pending_;
    pending_.clear();
    show(dir);
    return true;
  }

 private:
  static constexpr int32_t kBarHeight = AppStyle::kBarHeight;
  static constexpr int32_t kRowHeight = AppStyle::kRowHeight;
  static constexpr int32_t kListTop = AppStyle::kBarHeight + AppStyle::kGap;
  static constexpr size_t kMaxEntries = 200;

  struct Row {
    tinymd::ListItem<RGB> item;
    std::string subtitle;
  };

  tinymd::AppBar<RGB> bar_;
  tinymd::IconButton<RGB> upButton_, cancelSelection_, trash_;
  tinymd::FloatingActionButton<RGB> fab_;
  tinymd::Snackbar<RGB> snackbar_;
  tinymd::Container<RGB> list_;
  tinymd::Label<RGB> empty_;
  tinymd::Dialog<RGB> dialog_;
  tinymd::Button<RGB> cancelButton_, deleteButton_;
  std::deque<Row> rows_;
  std::vector<FileInfo> entries_;
  std::vector<bool> selected_;  // per entry
  bool selecting_ = false;
  std::string titleText_;
  std::string dir_ = "/";
  std::string pending_;

  /// Folders are rebuilt in tick(): the list cannot change while one of its rows runs a callback.
  void requestFolder(const std::string& dir) { pending_ = dir; }

  std::string newDocumentApp() {
    const AppInfo* info = context().registry().findForFile("new.txt");
    return info != nullptr ? info->name : std::string();
  }

  static std::vector<std::pair<std::string, IconPainter>>& typeIcons() {
    static std::vector<std::pair<std::string, IconPainter>> icons_ = {
        {".txt,.md,.csv,.log,.ini,.json,.xml,.cfg,.conf,.yaml,.yml,.h,.c,.cpp,.ino,.py,.js", icons::textFile},
        {".html,.htm", icons::textFile},
        {".mobi,.azw,.azw3,.prc,.epub,.pdf", icons::book},
        {".bmp,.jpg,.jpeg,.png,.gif", icons::image},
        {".eml", icons::mail},
        {".wav,.mp3,.aac,.m4a,.ogg,.flac", icons::music},
        {".avi,.mp4,.mpg,.mpeg,.mkv", icons::video},
    };
    return icons_;
  }

  static IconPainter iconFor(const FileInfo& e) {
    if (e.isDirectory) return icons::folder;
    for (const auto& entry : typeIcons()) {
      if (path::matchesExtension(e.name, entry.first)) return entry.second;
    }
    return icons::file;
  }

  void show(const std::string& dir) {
    dir_ = dir;
    list_.clearChildren();
    rows_.clear();
    entries_.clear();
    selected_.clear();
    selecting_ = false;
    updateBar();
    FileSystem* fs = fileSystem();
    if (fs == nullptr) {
      showMessage("No storage");
      return;
    }
    entries_ = fs->listSorted(dir_);
    if (entries_.size() > kMaxEntries) entries_.resize(kMaxEntries);
    selected_.assign(entries_.size(), false);
    if (entries_.empty()) {
      showMessage("This folder is empty");
      return;
    }
    int32_t y = kListTop;
    for (size_t index = 0; index < entries_.size(); ++index) {
      const FileInfo& e = entries_[index];
      rows_.emplace_back();
      Row& row = rows_.back();
      row.item = tinymd::ListItem<RGB>(AppStyle::card(width(), y), e.name.c_str(), iconFor(e));
      AppStyle::styleCard(row.item, theme());
      if (e.isDirectory) {
        row.subtitle = "Folder";
      } else {
        row.subtitle = path::formatSize(e.size);
        const AppInfo* app = context().registry().findForFile(e.name);
        if (app != nullptr) row.subtitle += "  -  " + app->name;
      }
      row.item.setSupportingText(row.subtitle.c_str());
      row.item.onClick = [this, index]() { activate(index); };
      list_.addChild(row.item);
      y += kRowHeight;
    }
    // room for the + button below the last row
    rows_.emplace_back();
    rows_.back().item = tinymd::ListItem<RGB>(tinymd::Bounds(0, y, width(), 72), "");
    rows_.back().item.setBackgroundColor(AppStyle::screenColor(context().isDarkMode()));
    rows_.back().item.enabled = false;
    list_.addChild(rows_.back().item);
    invalidate();
  }

  void showMessage(const char* text) {
    empty_ = tinymd::Label<RGB>(tinymd::Bounds(0, kBarHeight + 40, width(), 24), text, tinymd::TypographyRole::kBody);
    empty_.setAlign(tinymd::TextAlign::kCenter);
    list_.addChild(empty_);
    invalidate();
  }

  /// A tap on a row: open it, or (while selecting) select / deselect it.
  void activate(size_t index) {
    if (index >= entries_.size()) return;
    if (selecting_) {
      setSelected(index, !selected_[index]);
      return;
    }
    const FileInfo& e = entries_[index];
    const std::string p = path::join(dir_, e.name);
    if (e.isDirectory) {
      requestFolder(p);
    } else if (!context().open(p)) {
      snackbar_.show(("No app for " + (path::extension(p).empty() ? e.name : path::extension(p)) + " files").c_str());
    }
  }

  /// Long press: selects the row for deleting.
  bool onLongPress(int32_t x, int32_t y) {
    if (fileSystem() == nullptr) return false;
    const int32_t index = (y + list_.scrollOffset() - kListTop) / kRowHeight;
    if (x < 0 || index < 0 || index >= static_cast<int32_t>(entries_.size())) return false;
    setSelected(static_cast<size_t>(index), true);
    return true;
  }

  void setSelected(size_t index, bool selected) {
    if (index >= selected_.size()) return;
    selected_[index] = selected;
    if (index < rows_.size()) rows_[index].item.setSelected(selected);
    selecting_ = selectedCount() > 0;
    updateBar();
    invalidate();
  }

  void clearSelection() {
    for (size_t i = 0; i < selected_.size(); ++i) {
      selected_[i] = false;
      if (i < rows_.size()) rows_[i].item.setSelected(false);
    }
    selecting_ = false;
    updateBar();
    invalidate();
  }

  /// The app bar: the folder with the up arrow, or (while selecting) the
  /// number of selected entries with the cross and the bin.
  void updateBar() {
    if (selecting_) {
      titleText_ = std::to_string(selectedCount()) + " selected";
      bar_.leading = &cancelSelection_;
      bar_.trailing = &trash_;
      fab_.visible = false;
    } else {
      titleText_ = dir_ == "/" ? "Files" : path::fileName(dir_);
      bar_.leading = dir_ != "/" ? &upButton_ : nullptr;
      bar_.trailing = nullptr;
      fab_.visible = !newDocumentApp().empty() && fileSystem() != nullptr;
    }
    bar_.setTitle(titleText_.c_str());
  }

  /// Asks before deleting the selected entries.
  void askToDelete() {
    size_t count = 0, folders = 0;
    std::string single;
    for (size_t i = 0; i < entries_.size(); ++i) {
      if (!selected_[i]) continue;
      ++count;
      if (entries_[i].isDirectory) ++folders;
      single = entries_[i].name;
    }
    if (count == 0) return;
    std::string message = count == 1 ? single : std::to_string(count) + " items";
    if (folders > 0) message += folders == 1 && count == 1 ? " (a folder: with all its content)" : " (folders with all their content)";
    const int32_t w = width() - 32, h = 170;
    const tinymd::Bounds card(16, (height() - h) / 2, w, h);
    dialogMessage_ = message;
    dialog_ = tinymd::Dialog<RGB>(card, "Delete?", dialogMessage_.c_str());
    const int32_t by = card.bottom() - 48;
    cancelButton_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 200, by, 92, 36), "Cancel",
                                        tinymd::ButtonVariant::kText);
    deleteButton_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 100, by, 88, 36), "Delete");
    cancelButton_.onClick = [this]() { screen().dismissDialog(); };
    deleteButton_.onClick = [this]() {
      screen().dismissDialog();
      deleteSelected();
    };
    dialog_.addAction(cancelButton_);
    dialog_.addAction(deleteButton_);
    screen().presentDialog(dialog_);
  }

  std::string dialogMessage_;
};

}  // namespace tinyos
