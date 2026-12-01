#pragma once
#include <deque>
#include <string>
#include <vector>

#include "TinyOS/Core/JsonText.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/Settings.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief The tasks of the to-do app, stored as a JSON file with TinyJSON:
 *
 *   {"items": [{"text": "Buy milk", "done": false}, {"text": "Call Bob", "done": true}]}
 */
class TodoList {
 public:
  struct Item {
    std::string text;
    bool done = false;
  };

  /// Largest file that is read.
  static constexpr size_t kMaxBytes = 32 * 1024;

  /// Uses the file at path of the storage and loads it (if it exists).
  bool begin(FileSystem* fs, const std::string& path = "/.tinyos/todo.json") {
    fs_ = fs;
    path_ = path;
    return load();
  }

  bool load() {
    items_.clear();
    std::string json;
    if (fs_ == nullptr || !fs_->readText(path_, json, kMaxBytes)) return false;
    return parse(json);
  }

  /// Reads the tasks from JSON text (the fields of an item: text, then done).
  bool parse(const std::string& json) {
    items_.clear();
    Item current;
    auto onText = jsonText([this, &current](const std::string& text) {  // any length
      current = Item();
      current.text = text;
      items_.push_back(current);  // done follows (optional)
      return true;
    });
    auto onDone = [this](const TinyJSON::Value& v) {
      bool done = false;
      if (!items_.empty() && v.as(done)) items_.back().done = done;
      return true;
    };
    TinyJSON::Reader reader;
    reader.onString("items[].text", onText);
    reader.on("items[].done", onDone);
    return reader.parse(json.data(), json.size()).error == TinyJSON::Error::None;
  }

  /// Writes the file (the folder is created if needed).
  bool save() {
    if (fs_ == nullptr) return false;
    const std::string folder = path::parent(path_);
    if (folder != "/" && !fs_->isDirectory(folder)) fs_->makeDirectory(folder);
    return fs_->writeText(path_, toJson());
  }

  std::string toJson() const {
    struct StringSink : public TinyJSON::Sink {
      std::string text;
      TinyJSON::Error write(const char* data, size_t length) override {
        text.append(data, length);
        return TinyJSON::Error::None;
      }
    } sink;
    TinyJSON::Writer writer(sink);
    writer.beginObject();
    writer.beginArray("items");
    for (const Item& item : items_) {
      writer.beginObject();
      writer.write("text", item.text.c_str());
      writer.write("done", item.done);
      writer.endObject();
    }
    writer.endArray();
    writer.endObject();
    return sink.text;
  }

  // ---- changes (each one is saved) ----------------------------------------------

  void add(const std::string& text) {
    items_.push_back(Item{text, false});
    save();
  }
  void setDone(size_t index, bool done) {
    if (index >= items_.size()) return;
    items_[index].done = done;
    save();
  }
  void remove(size_t index) {
    if (index >= items_.size()) return;
    items_.erase(items_.begin() + static_cast<long>(index));
    save();
  }
  /// Removes the done items; returns how many.
  size_t clearDone() {
    const size_t before = items_.size();
    std::vector<Item> open;
    for (const Item& item : items_)
      if (!item.done) open.push_back(item);
    items_.swap(open);
    if (items_.size() != before) save();
    return before - items_.size();
  }

  const std::vector<Item>& items() const { return items_; }
  size_t size() const { return items_.size(); }
  size_t doneCount() const {
    size_t n = 0;
    for (const Item& item : items_) n += item.done ? 1 : 0;
    return n;
  }

 private:
  FileSystem* fs_ = nullptr;
  std::string path_ = "/.tinyos/todo.json";
  std::vector<Item> items_;
};

/**
 * @brief A simple to-do list.
 *
 * - Tap a task to mark it done (or not done again).
 * - The + button adds a task: its text is entered with the on-screen keyboard
 *   (the check mark in the app bar or Done adds it, the cross cancels).
 * - Long press a task to delete it.
 * - The menu has "Clear completed" (removes the done tasks) and "Exit".
 *
 * The tasks are kept in /.tinyos/todo.json (TodoList, TinyJSON).
 */
class TodoApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "To-do";

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<TodoApp>(name, icons::todo).setColor(0x7CB342);
  }

  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (adding_) {
      endAdding();
      return true;
    }
    return false;
  }

  /// The tasks (e.g. for tests).
  TodoList& list() { return list_; }
  bool isAdding() const { return adding_; }

  /// Adds a task (without the form). False if the text is empty.
  bool add(const std::string& input) {
    std::string text = input;
    while (!text.empty() && text.front() == ' ') text.erase(text.begin());
    while (!text.empty() && text.back() == ' ') text.pop_back();
    if (text.empty()) return false;
    list_.add(text);
    rebuild_ = true;
    return true;
  }

  /// Marks the task done / not done.
  void toggle(size_t index) {
    if (index >= list_.size()) return;
    list_.setDone(index, !list_.items()[index].done);
    styleRow(index);
    updateTitle();
    invalidate();
  }

 protected:
  void build(const Intent&) override {
    const int32_t w = width(), h = height();
    list_.begin(fileSystem());

    bar_ = AppStyle::appBar(w, kName, theme());
    menuButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawMenu<RGB>);
    menuButton_.onClick = [this]() {
      keyboard_.hide();
      screen().presentDialog(menu_);
    };
    bar_.trailing = &menuButton_;
    cancelButton_ = tinymd::IconButton<RGB>(bar_.leadingRect(), tinymd::drawClose<RGB>);
    cancelButton_.onClick = [this]() { endAdding(); };
    confirmButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawCheckmark<RGB>);
    confirmButton_.onClick = [this]() { confirmAdd(); };

    // the menu
    const int32_t menuW = 180;
    menu_ = tinymd::Menu<RGB>(tinymd::Bounds(w - menuW - 4, AppStyle::kBarHeight, menuW, 2 * kMenuItemHeight));
    menu_.onOutsideTap = [this]() { screen().dismissDialog(); };
    clearItem_ = tinymd::ListItem<RGB>(menu_.itemRect(0, kMenuItemHeight), "Clear completed", icons::trash);
    clearItem_.onClick = [this]() {
      screen().dismissDialog();
      const size_t removed = list_.clearDone();
      snackbar_.show(removed == 0 ? "No completed tasks" : (std::to_string(removed) + " removed").c_str(), nullptr,
                     2000);
      rebuild_ = true;
    };
    exitItem_ = tinymd::ListItem<RGB>(menu_.itemRect(1, kMenuItemHeight), "Exit", tinymd::drawClose<RGB>);
    exitItem_.onClick = [this]() {
      screen().dismissDialog();
      context().finish();
    };
    menu_.addItem(clearItem_);
    menu_.addItem(exitItem_);

    // the list of the tasks
    rows_list_ = tinymd::Container<RGB>(tinymd::Bounds(0, AppStyle::kBarHeight, w, h - AppStyle::kBarHeight));
    rows_list_.onLongPress = [this](int32_t x, int32_t y) { return onLongPress(x, y); };
    fab_ = tinymd::FloatingActionButton<RGB>(tinymd::Bounds(w - 72, h - 72, 56, 56), tinymd::drawPlus<RGB>);
    fab_.onClick = [this]() { startAdding(); };

    // the form for a new task
    field_ = tinymd::TextField<RGB>(
        tinymd::Bounds(AppStyle::kMargin, AppStyle::kBarHeight + 16, w - 2 * AppStyle::kMargin, 44), "New task");
    AppStyle::styleField(field_, theme());
    field_.onSubmit = [this]() { confirmAdd(); };  // the Done key
    field_.visible = false;
    int32_t kbH = h * 2 / 5;
    if (kbH < 140) kbH = 140;
    if (kbH > 220) kbH = 220;
    keyboard_ = tinymd::Keyboard<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    keyboard_.manage(field_);
    snackbar_ = tinymd::Snackbar<RGB>(tinymd::Bounds(8, h - 56, w - 16, 48));

    screen().addWidget(rows_list_);
    screen().addWidget(field_);
    screen().addFixedWidget(bar_);
    screen().addFixedWidget(fab_);
    screen().addFixedWidget(keyboard_);
    screen().addFixedWidget(snackbar_);
    fill();
    updateTitle();
    if (fileSystem() == nullptr) snackbar_.show("No storage: the tasks are not kept");
  }

  bool tick(uint32_t) override {
    if (!rebuild_) return false;
    rebuild_ = false;
    fill();
    updateTitle();
    return true;
  }

 private:
  static constexpr int32_t kMenuItemHeight = 44;

  TodoList list_;
  tinymd::AppBar<RGB> bar_;
  tinymd::IconButton<RGB> menuButton_, cancelButton_, confirmButton_;
  tinymd::Menu<RGB> menu_;
  tinymd::ListItem<RGB> clearItem_, exitItem_;
  tinymd::Container<RGB> rows_list_;
  std::deque<tinymd::ListItem<RGB>> rows_;
  tinymd::ListItem<RGB> spacer_;
  tinymd::Label<RGB> empty_;
  tinymd::FloatingActionButton<RGB> fab_;
  tinymd::TextField<RGB> field_;
  tinymd::Keyboard<RGB> keyboard_;
  tinymd::Snackbar<RGB> snackbar_;
  tinymd::Dialog<RGB> dialog_;
  tinymd::Button<RGB> dialogNo_, dialogYes_;
  std::string titleText_, dialogText_;
  bool adding_ = false;
  bool rebuild_ = false;

  /// Rebuilds the rows (only from tick(): not while a row runs its callback).
  void fill() {
    rows_list_.clearChildren();
    rows_.clear();
    const int32_t top = AppStyle::kBarHeight + AppStyle::kGap;
    if (list_.size() == 0) {
      empty_ = tinymd::Label<RGB>(tinymd::Bounds(0, top + 40, width(), 24), "No tasks: add one with +",
                                  tinymd::TypographyRole::kBody);
      empty_.setAlign(tinymd::TextAlign::kCenter);
      rows_list_.addChild(empty_);
      return;
    }
    int32_t y = top;
    for (size_t i = 0; i < list_.size(); ++i) {
      rows_.emplace_back(AppStyle::card(width(), y), list_.items()[i].text.c_str());
      AppStyle::styleCard(rows_.back(), theme());
      rows_.back().onClick = [this, i]() { toggle(i); };
      rows_list_.addChild(rows_.back());
      styleRow(i);
      y += AppStyle::kRowHeight;
    }
    // room for the + button below the last row
    spacer_ = tinymd::ListItem<RGB>(tinymd::Bounds(0, y, width(), 72), "");
    spacer_.setBackgroundColor(AppStyle::screenColor(context().isDarkMode()));
    spacer_.enabled = false;
    rows_list_.addChild(spacer_);
  }

  /// A done task: checked box and grey text.
  void styleRow(size_t i) {
    if (i >= rows_.size() || i >= list_.size()) return;
    const bool done = list_.items()[i].done;
    tinymd::ListItem<RGB>& row = rows_[i];
    row.setIcon(done ? icons::checkboxChecked : icons::checkbox);
    row.setTitleColor(done ? theme().colors.outline
                           : (AppStyle::isDark(theme()) ? theme().colors.onSurface : RGB::fromRGB(0, 0, 0)));
    row.setSupportingText(done ? "Done" : "");
  }

  void updateTitle() {
    if (adding_) return;
    titleText_ = kName;
    if (list_.size() > 0) {
      titleText_ += "  (" + std::to_string(list_.size() - list_.doneCount()) + " open)";
    }
    bar_.setTitle(titleText_.c_str());
  }

  // ---- adding ----------------------------------------------------------------------

  void startAdding() {
    adding_ = true;
    field_.setText("");
    field_.visible = true;
    rows_list_.visible = false;
    fab_.visible = false;
    bar_.leading = &cancelButton_;
    bar_.trailing = &confirmButton_;
    bar_.setTitle("New task");
    if (field_.onFocus) field_.onFocus();  // shows the keyboard for the field
    field_.focus();
    invalidate();
  }

  void endAdding() {
    adding_ = false;
    field_.blur();
    keyboard_.hide();
    field_.visible = false;
    rows_list_.visible = true;
    fab_.visible = true;
    bar_.leading = nullptr;
    bar_.trailing = &menuButton_;
    updateTitle();
    invalidate();
  }

  void confirmAdd() {
    if (!add(field_.text())) {
      snackbar_.show("Enter a task");
      return;
    }
    endAdding();
  }

  // ---- deleting --------------------------------------------------------------------

  bool onLongPress(int32_t x, int32_t y) {
    const int32_t top = AppStyle::kBarHeight + AppStyle::kGap;
    const int32_t index = (y + rows_list_.scrollOffset() - top) / AppStyle::kRowHeight;
    if (x < 0 || y < top || index < 0 || index >= static_cast<int32_t>(list_.size())) return false;
    askToDelete(static_cast<size_t>(index));
    return true;
  }

  void askToDelete(size_t index) {
    const int32_t w = width() - 32, h = 150;
    const tinymd::Bounds card(16, (height() - h) / 2, w, h);
    dialogText_ = list_.items()[index].text;
    dialog_ = tinymd::Dialog<RGB>(card, "Delete task?", dialogText_.c_str());
    const int32_t by = card.bottom() - 48;
    dialogNo_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 200, by, 92, 36), "Cancel",
                                    tinymd::ButtonVariant::kText);
    dialogYes_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 100, by, 88, 36), "Delete");
    dialogNo_.onClick = [this]() { screen().dismissDialog(); };
    dialogYes_.onClick = [this, index]() {
      screen().dismissDialog();
      list_.remove(index);
      rebuild_ = true;
    };
    dialog_.addAction(dialogNo_);
    dialog_.addAction(dialogYes_);
    screen().presentDialog(dialog_);
  }
};

}  // namespace tinyos
