#pragma once
#include <string>
#include <vector>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief A simple editor for text files.
 *
 * Started with Intent::view(path) it edits that file; with
 * Intent::create(folder) it starts an empty document in that folder. Started
 * without a file (e.g. from the home screen) it opens the document of last
 * time (AppContext::lastDocument()), else an empty one. The on-screen
 * keyboard appears when the text is tapped; text is added at the end and
 * removed from the end (TextArea).
 *
 * The menu (top right) has:
 * - New: an empty document in the same folder (asks to save changes first)
 * - Open: choose another file (asks to save changes first)
 * - Save: writes the file; a new document asks for its name first
 * - Save as: asks for a new name (in the folder of the document)
 * - Exit: closes the editor (asks to save changes first)
 *
 * A name without an extension gets ".txt". Saving over another existing file
 * asks for confirmation. Files larger than TINYOS_EDITOR_MAX_BYTES are shown
 * read only.
 */
class EditorApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Editor";
  /// The documents the editor opens.
  static constexpr const char* kFileTypes =
      ".txt,.md,.csv,.log,.ini,.json,.xml,.html,.htm,.cfg,.conf,.yaml,.yml,.h,.c,.cpp,.ino,.py,.js";

  /// Registers the editor for plain text files.
  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<EditorApp>(name, icons::editor).setColor(0x1E88E5).setFileTypes(kFileTypes);
  }

  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (naming_) {
      endNaming();
      return true;
    }
    if (keyboard_.visible) {
      keyboard_.hide();
      text_.blur();
      invalidate();
      return true;
    }
    if (modified_ && !readOnly_) {
      askToSave(After::kFinish);
      return true;
    }
    return false;
  }

  void saveState(Intent& intent) override {
    intent = path_.empty() ? Intent::create(folder_) : Intent::view(path_);
  }

  /// The path of the document ("" until a new document is saved).
  const std::string& path() const { return path_; }
  /// The folder of the document (new documents are saved there).
  const std::string& folder() const { return folder_; }
  /// The text being edited.
  const std::string& text() const { return text_.text(); }
  bool isModified() const { return modified_; }
  /// True while the editor asks for a file name.
  bool isAskingForName() const { return naming_; }

  /// Save: writes the document, or asks for its name if it has none yet.
  /// Returns true if it was written.
  bool save() {
    if (!canWrite()) return false;
    if (path_.empty()) {
      askForName(After::kNone);
      return false;
    }
    return writeTo(path_);
  }

  /// Save as: asks for a new file name.
  void saveAs() {
    if (canWrite()) askForName(After::kNone);
  }

  /// Saves under the name (in folder()) without asking; an existing file is
  /// replaced. Returns true if it was written.
  bool saveAs(const std::string& name) {
    std::string target;
    if (!canWrite() || !targetFor(name, target)) return false;
    return writeTo(target);
  }

  /// Starts an empty document in folder() (changes are discarded: see the
  /// menu for asking). It gets its name with the first save.
  void newDocument() {
    if (naming_) endNaming();
    path_.clear();
    readOnly_ = false;
    text_.setText("");
    keyboard_.hide();
    modified_ = false;
    updateTitle();
    invalidate();
  }

  /// Opens another file (changes are discarded: see the menu for asking).
  bool openFile(const std::string& p) {
    load(p);
    invalidate();
    return !p.empty() && path_ == p;
  }

  /// Shows the menu.
  void showMenu() {
    keyboard_.hide();
    screen().presentDialog(menu_);
  }

 protected:
  void build(const Intent& intent) override {
    const int32_t w = width(), h = height();
    bar_ = AppStyle::appBar(w, "", theme());
    menuButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawMenu<RGB>);
    menuButton_.onClick = [this]() { showMenu(); };
    bar_.trailing = &menuButton_;

    text_ = tinymd::TextArea<RGB>(textBounds(false), nullptr, "Tap to type");
    text_.setOutlined(false);  // the text fills the area like a page
    text_.setMaxLength(TINYOS_EDITOR_MAX_BYTES);
    AppStyle::styleField(text_, theme());
    text_.onChange = [this](const std::string&) {
      if (!modified_) {
        modified_ = true;
        updateTitle();
      }
    };

    int32_t kbH = h * 2 / 5;
    if (kbH < 140) kbH = 140;
    if (kbH > 220) kbH = 220;
    keyboard_ = tinymd::Keyboard<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    keyboard_.manage(text_);
    snackbar_ = tinymd::Snackbar<RGB>(tinymd::Bounds(8, h - 56, w - 16, 48));

    buildNameForm();
    buildMenu();

    screen().addWidget(text_);
    screen().addWidget(nameFolder_);
    screen().addWidget(nameField_);
    screen().addFixedWidget(bar_);
    screen().addFixedWidget(keyboard_);  // after the fields: drawn on top
    screen().addFixedWidget(snackbar_);
    showNameForm(false);

    const std::string last = context().lastDocument();
    if (intent.isView() && !intent.path.empty()) {
      load(intent.path);
    } else if (!intent.is(kActionNew) && !last.empty() && fileSystem() != nullptr && fileSystem()->exists(last)) {
      load(last);  // started from the home screen: the document of last time
    } else {
      if (!intent.path.empty()) folder_ = intent.path;
      updateTitle();
    }
    if (fileSystem() == nullptr) snackbar_.show("No storage: the text cannot be saved");
  }

  bool tick(uint32_t) override {
    bool changed = false;
    if (!pendingOpen_.empty()) {
      const std::string p = pendingOpen_;
      pendingOpen_.clear();
      load(p);
      changed = true;
    }
    if (keyboard_.visible != keyboardShown_) {
      // make room for the keyboard
      keyboardShown_ = keyboard_.visible;
      text_.bounds = textBounds(keyboardShown_);
      changed = true;
    }
    return changed;
  }

 private:
  /// What happens after a save (that may first ask for the name).
  enum class After { kNone, kFinish, kOpen, kNew };

  static constexpr int32_t kBarHeight = AppStyle::kBarHeight;
  tinymd::AppBar<RGB> bar_;
  tinymd::IconButton<RGB> menuButton_;
  tinymd::TextArea<RGB> text_;
  tinymd::Keyboard<RGB> keyboard_;
  tinymd::Snackbar<RGB> snackbar_;
  // the menu
  tinymd::Menu<RGB> menu_;
  tinymd::ListItem<RGB> newItem_, openItem_, saveItem_, saveAsItem_, exitItem_;
  // the questions
  tinymd::Dialog<RGB> dialog_;
  tinymd::Button<RGB> dialogNo_, dialogYes_;
  tinymd::FileDialog<RGB> fileDialog_;
  // asking for the file name: cancel and save are in the app bar, so the
  // form stays above the keyboard on small screens
  tinymd::Label<RGB> nameFolder_;
  tinymd::TextField<RGB> nameField_;
  tinymd::IconButton<RGB> nameCancel_, nameSave_;
  std::string folderText_;

  std::string path_;
  std::string folder_ = "/";
  std::string pendingOpen_;
  bool modified_ = false;
  bool readOnly_ = false;
  bool keyboardShown_ = false;
  bool naming_ = false;
  After after_ = After::kNone;

  tinymd::Bounds textBounds(bool withKeyboard) const {
    const int32_t bottom = withKeyboard ? keyboard_.bounds.y : height();
    // the whole space below the app bar: no margins, no frame (TextArea without the outline)
    return tinymd::Bounds(0, kBarHeight, width(), bottom - kBarHeight);
  }

  // ---- menu ---------------------------------------------------------------------

  void buildMenu() {
    const int32_t menuW = 160;
    const int32_t kMenuItemHeight = AppStyle::menuItemHeight(height(), 5);
    menu_ = tinymd::Menu<RGB>(tinymd::Bounds(width() - menuW - 4, kBarHeight, menuW, 5 * kMenuItemHeight));
    menu_.onOutsideTap = [this]() { screen().dismissDialog(); };
    addMenuItem(newItem_, 0, "New", icons::file, [this]() { menuNew(); });
    addMenuItem(openItem_, 1, "Open", icons::folder, [this]() { menuOpen(); });
    addMenuItem(saveItem_, 2, "Save", icons::save, [this]() { save(); });
    addMenuItem(saveAsItem_, 3, "Save as", icons::editor, [this]() { saveAs(); });
    addMenuItem(exitItem_, 4, "Exit", tinymd::drawClose<RGB>, [this]() { menuExit(); });
  }

  void addMenuItem(tinymd::ListItem<RGB>& item, int index, const char* title, IconPainter icon,
                   std::function<void()> action) {
    item = tinymd::ListItem<RGB>(menu_.itemRect(index, AppStyle::menuItemHeight(height(), 5)), title, icon);
    item.onClick = [this, action]() {
      screen().dismissDialog();
      action();
    };
    menu_.addItem(item);
  }

  void menuNew() {
    if (modified_ && !readOnly_) {
      askToSave(After::kNew);
    } else {
      newDocument();
    }
  }

  void menuOpen() {
    if (modified_ && !readOnly_) {
      askToSave(After::kOpen);
    } else {
      showOpenDialog();
    }
  }

  void menuExit() {
    if (modified_ && !readOnly_) {
      askToSave(After::kFinish);
    } else {
      context().finish();
    }
  }

  void showOpenDialog() {
    FileSystem* fs = fileSystem();
    if (fs == nullptr) {
      snackbar_.show("No storage");
      return;
    }
    fileDialog_.listDirectory = [this](const std::string& dir) {
      std::vector<tinymd::FileEntry> result;
      FileSystem* storage = fileSystem();
      if (storage == nullptr) return result;
      for (const FileInfo& e : storage->listSorted(dir)) result.push_back(tinymd::FileEntry{e.name, e.isDirectory});
      return result;
    };
    // loaded in tick(): the dialog is still running the callback of its row
    fileDialog_.onSelect = [this](const std::string& p) {
      screen().dismissDialog();
      pendingOpen_ = p;
    };
    fileDialog_.onCancel = [this]() { screen().dismissDialog(); };
    fileDialog_.setTheme(theme());
    fileDialog_.open(tinymd::Bounds(8, 8, width() - 16, height() - 16), "Open", folder_, kFileTypes);
    screen().presentDialog(fileDialog_.panel());
  }

  void after(After action) {
    if (action == After::kFinish) context().finish();
    if (action == After::kOpen) showOpenDialog();
    if (action == After::kNew) newDocument();
  }

  // ---- questions -------------------------------------------------------------------

  /// A dialog with two buttons; yes is the filled one on the right.
  void ask(const char* title, const char* message, const char* no, const char* yes, std::function<void()> onNo,
           std::function<void()> onYes) {
    keyboard_.hide();
    const int32_t w = width() - 32, h = 150;
    const tinymd::Bounds card(16, (height() - h) / 2, w, h);
    dialog_ = tinymd::Dialog<RGB>(card, title, message);
    const int32_t by = card.bottom() - 48;
    dialogNo_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 200, by, 92, 36), no, tinymd::ButtonVariant::kText);
    dialogYes_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 100, by, 88, 36), yes);
    dialogNo_.onClick = [this, onNo]() {
      screen().dismissDialog();
      onNo();
    };
    dialogYes_.onClick = [this, onYes]() {
      screen().dismissDialog();
      onYes();
    };
    dialog_.addAction(dialogNo_);
    dialog_.addAction(dialogYes_);
    screen().presentDialog(dialog_);
  }

  /// Save changes? Discard continues without saving, Save saves first (asking
  /// for the name of a new document); then `action` follows.
  void askToSave(After action) {
    ask(
        "Save changes?", "The document was changed.", "Discard", "Save",
        [this, action]() {
          modified_ = false;
          updateTitle();
          after(action);
        },
        [this, action]() {
          if (path_.empty()) {
            askForName(action);
          } else if (writeTo(path_)) {
            after(action);
          }
        });
  }

  // ---- the file name -----------------------------------------------------------------

  void buildNameForm() {
    const int32_t w = width();
    nameFolder_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin, kBarHeight + 4, w - 2 * AppStyle::kMargin, 18), "",
                                     tinymd::TypographyRole::kLabel);
    nameFolder_.setVariantColor(true);
    nameField_ = tinymd::TextField<RGB>(tinymd::Bounds(AppStyle::kMargin, kBarHeight + 24, w - 2 * AppStyle::kMargin, 44),
                                        "File name");
    AppStyle::styleField(nameField_, theme());
    nameField_.onSubmit = [this]() { confirmName(); };  // the Done key
    keyboard_.manage(nameField_);
    nameCancel_ = tinymd::IconButton<RGB>(bar_.leadingRect(), tinymd::drawClose<RGB>);
    nameSave_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawCheckmark<RGB>);
    nameCancel_.onClick = [this]() { endNaming(); };
    nameSave_.onClick = [this]() { confirmName(); };
  }

  void showNameForm(bool show) {
    nameFolder_.visible = nameField_.visible = show;
    text_.visible = !show;
    bar_.leading = show ? &nameCancel_ : nullptr;
    bar_.trailing = show ? &nameSave_ : &menuButton_;
    if (show) {
      bar_.setTitle("Save as");
    } else {
      updateTitle();
    }
  }

  /// Shows the form for the file name; `action` follows the save.
  void askForName(After action) {
    after_ = action;
    naming_ = true;
    text_.blur();
    folderText_ = "in " + folder_;
    nameFolder_.setText(folderText_.c_str());
    nameField_.setText(path_.empty() ? suggestedName().c_str() : path::fileName(path_).c_str());
    showNameForm(true);
    // focus the field: the keyboard appears for it
    if (nameField_.onFocus) nameField_.onFocus();
    nameField_.focus();
    invalidate();
  }

  void endNaming() {
    naming_ = false;
    nameField_.blur();
    keyboard_.hide();
    showNameForm(false);
    invalidate();
  }

  void confirmName() {
    std::string target;
    if (!targetFor(nameField_.text(), target)) return;
    const After action = after_;
    FileSystem* fs = fileSystem();
    if (target != path_ && fs != nullptr && fs->exists(target)) {
      ask("Replace?", (path::fileName(target) + " exists already.").c_str(), "Cancel", "Replace", []() {},
          [this, target, action]() {
            if (writeTo(target)) after(action);
          });
      return;
    }
    if (writeTo(target)) after(action);
  }

  /// The path for a file name in the folder; false (with a message) if the name is not valid.
  bool targetFor(const std::string& input, std::string& target) {
    std::string name = input;
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    while (!name.empty() && name.back() == ' ') name.pop_back();
    if (name.empty() || name == "." || name == "..") {
      snackbar_.show("Enter a file name");
      return false;
    }
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
      snackbar_.show("The name must not contain / or \\");
      return false;
    }
    if (path::extension(name).empty()) name += ".txt";
    target = path::join(folder_, name);
    return true;
  }

  std::string suggestedName() {
    FileSystem* fs = fileSystem();
    for (int i = 1; i < 1000 && fs != nullptr; ++i) {
      const std::string name = "note-" + std::to_string(i) + ".txt";
      if (!fs->exists(path::join(folder_, name))) return name;
    }
    return "note.txt";
  }

  // ---- files ----------------------------------------------------------------------------

  bool canWrite() {
    if (fileSystem() == nullptr) {
      snackbar_.show("No storage");
      return false;
    }
    if (readOnly_) {
      snackbar_.show("The file is read only");
      return false;
    }
    return true;
  }

  bool writeTo(const std::string& target) {
    FileSystem* fs = fileSystem();
    if (fs == nullptr || !fs->writeText(target, text_.text())) {
      snackbar_.show("Could not save the file");
      return false;
    }
    path_ = target;
    folder_ = path::parent(target);
    context().rememberDocument(path_);
    modified_ = false;
    if (naming_) endNaming();
    updateTitle();
    snackbar_.show(("Saved " + path::fileName(path_)).c_str(), nullptr, 2000);
    invalidate();
    return true;
  }

  void load(const std::string& p) {
    FileSystem* fs = fileSystem();
    path_ = p;
    folder_ = path::parent(p);
    readOnly_ = false;
    std::string content;
    bool truncated = false;
    if (fs != nullptr && fs->readText(path_, content, TINYOS_EDITOR_MAX_BYTES, &truncated)) {
      text_.setText(content.c_str());
      context().rememberDocument(path_);
      if (truncated) {
        readOnly_ = true;
        snackbar_.show("File too large: opened read only");
      }
    } else {
      text_.setText("");
      if (fs != nullptr && fs->exists(path_)) {
        readOnly_ = true;
        snackbar_.show("Could not read the file");
      }
    }
    keyboard_.hide();
    modified_ = false;
    updateTitle();
  }

  void updateTitle() {
    std::string title = path_.empty() ? "New document" : path::fileName(path_);
    if (modified_) title += " *";
    if (readOnly_) title += " (read only)";
    bar_.setTitle(title.c_str());
  }
};

}  // namespace tinyos
