#pragma once
/**
 * @file EBookApp.h
 * @brief The book reader of TinyMobi (MobiReaderApp) as a TinyOS app.
 * Needs https://github.com/pschatzmann/TinyMobi, TinyJPEG and TinyFonts.
 */
#include <stdio.h>
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "TinyMobi.h"
#include "TinyMobi/MobiReaderApp.h"
#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief A few blocks of a file in memory. TinyMobi reads compressed books
 * (HUFF/CDIC) and KF8 books in small pieces at many places; on an SD card
 * each of them would be a seek and a read of the card.
 */
class FileReadCache {
 public:
  static constexpr size_t kBlockSize = 4096;
  static constexpr size_t kBlocks = 4;

  /// Forgets the blocks (e.g. another file was opened).
  void clear() {
    for (Block& b : blocks_) b.len = 0;
  }

  size_t read(FileHandle& file, uint32_t pos, uint8_t* buf, size_t n) {
    if (n >= kBlockSize) {  // large reads (e.g. a record) go to the file
      if (!file.seek(pos)) return 0;
      return file.read(buf, n);
    }
    size_t out = 0;
    while (out < n) {
      const uint32_t p = pos + static_cast<uint32_t>(out);
      Block* b = block(file, p - p % kBlockSize);
      if (b == nullptr || p - b->start >= b->len) break;  // the end of the file
      size_t count = b->len - (p - b->start);
      if (count > n - out) count = n - out;
      memcpy(buf + out, b->data.data() + (p - b->start), count);
      out += count;
    }
    return out;
  }

 private:
  struct Block {
    uint32_t start = 0;
    uint32_t len = 0;  // 0: empty
    uint32_t used = 0;
    std::vector<uint8_t> data;
  };
  Block blocks_[kBlocks];
  uint32_t clock_ = 0;

  /// The block at start: from memory, or read into the least recently used one.
  Block* block(FileHandle& file, uint32_t start) {
    Block* oldest = &blocks_[0];
    for (Block& b : blocks_) {
      if (b.len > 0 && b.start == start) {
        b.used = ++clock_;
        return &b;
      }
      if (b.len == 0 || b.used < oldest->used) oldest = &b;
    }
    oldest->data.resize(kBlockSize);
    oldest->len = 0;
    if (!file.seek(start)) return nullptr;
    oldest->len = static_cast<uint32_t>(file.read(oldest->data.data(), kBlockSize));
    oldest->start = start;
    oldest->used = ++clock_;
    return oldest->len > 0 ? oldest : nullptr;
  }
};

/// TinyMobi source on a TinyOS FileHandle: the slot can be pointed to another
/// open file (another book) while the document keeps the source. With a cache
/// the small reads come from memory.
struct FileHandleSource {
  std::unique_ptr<FileHandle>* file = nullptr;
  FileReadCache* cache = nullptr;

  uint32_t size() { return has() ? (*file)->size() : 0; }
  size_t read(uint32_t pos, void* buf, size_t n) {
    if (!has()) return 0;
    if (cache != nullptr) return cache->read(**file, pos, static_cast<uint8_t*>(buf), n);
    if (!(*file)->seek(pos)) return 0;
    return (*file)->read(static_cast<uint8_t*>(buf), n);
  }

 private:
  bool has() const { return file != nullptr && *file; }
};

/**
 * @brief E-book reader for MOBI / AZW / AZW3 / PRC books. Opened with a book
 * (Intent::view(path), e.g. from the file browser) it shows the book;
 * otherwise its open dialog lists the books of the storage. "Close" in its
 * menu (or back) returns to the previous app.
 */
class EBookApp : public Application {
 public:
  static constexpr const char* kName = "E-Book";
  using Doc = tinymobi::MobiDocument<FileHandleSource>;
  using Reader = tinymobi::MobiReaderApp<RGB, Doc>;

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    // immersive: the book full screen; a double tap on the page shows the bars
    return os.registerApp<EBookApp>(name, icons::book)
        .setColor(0x6D4C41)
        .setFileTypes(".mobi,.azw,.azw3,.prc")
        .setImmersive();
  }

  /// Shows the loading screen at once: opening a book and decoding its cover
  /// take a while on a microcontroller, so that is done by the next update()
  /// calls, after the screen was drawn.
  bool begin(AppContext& context, const Intent& intent) override {
    context_ = &context;
    intent_ = intent;
    showLoading();
    return true;
  }

  void update() override {
    if (loading_) {
      loading_->update();
      // the first frames draw the loading screen; then the (blocking) work
      if (++loadingFrames_ < kLoadingFrames) return;
      loading_.reset();  // only one tinymd::App may exist
      loadingBar_.reset();
      startReader(intent_);
      return;
    }
    if (reader_) reader_->update();
  }

  /// Back closes the open dialog (when a book is open below it).
  bool onBack() override {
    if (reader_ && reader_->isFileDialogOpen() && !bookPath_.empty()) {
      reader_->closeFileDialog();
      return true;
    }
    return false;
  }

  void saveState(Intent& intent) override {
    if (!reader_) return;  // still loading: the intent it was started with
    intent = bookPath_.empty() ? Intent() : Intent::view(bookPath_);
  }

  /// The path of the open book ("" if none).
  const std::string& bookPath() const { return bookPath_; }
  /// True while the loading screen is shown.
  bool isLoading() const { return static_cast<bool>(loading_); }
  /// The reader of TinyMobi (nullptr while loading).
  Reader* reader() { return reader_.get(); }

  /// The file of a cached cover: key (from TinyMobi) names the book and the
  /// screen size (see MobiReaderApp::loadCachedCover).
  static std::string coverCachePath(const std::string& key) { return std::string(kCoverCache) + "/" + key + ".raw"; }

  /// The folder of the cached covers.
  static constexpr const char* kCoverCache = "/.tinyos/covers";

  /// The file of the last reading position of a book (key from TinyMobi).
  static std::string positionPath(const std::string& key) { return std::string(kPositions) + "/" + key + ".pos"; }
  /// The folder of the reading positions.
  static constexpr const char* kPositions = "/.tinyos/positions";

 private:
  static constexpr int kLoadingFrames = 3;
  static constexpr uint32_t kCoverMagic = 0x31564354;  // "TCV1"

  AppContext* context_ = nullptr;
  Intent intent_;
  // the loading screen (a tinymd::App of its own, removed before the reader starts)
  std::unique_ptr<tinymd::App<RGB>> loading_;
  std::unique_ptr<tinymd::AppBar<RGB>> loadingBar_;
  tinymd::CircularProgressIndicator<RGB> spinner_;
  tinymd::Label<RGB> loadingText_;
  std::string loadingMessage_;
  int loadingFrames_ = 0;
  // declaration order = reverse destruction order: the reader goes first
  std::unique_ptr<FileHandle> file_;
  FileReadCache cache_;  // the blocks of file_
  std::unique_ptr<Doc> doc_;
  std::unique_ptr<Reader> reader_;
  std::string bookPath_;

  /// The app bar, a spinner and the name of the book.
  void showLoading() {
    loading_.reset(new tinymd::App<RGB>(context_->board(), context_->theme()));
    loading_->begin();
    tinymd::Screen<RGB>& screen = loading_->screen();
    screen.setBackgroundColor(AppStyle::screenColor(context_->isDarkMode()));
    const int32_t w = static_cast<int32_t>(loading_->width()), h = static_cast<int32_t>(loading_->height());
    loadingBar_.reset(new tinymd::AppBar<RGB>(AppStyle::appBar(w, kName, context_->theme())));
    screen.addFixedWidget(*loadingBar_);
    const int32_t size = 48, y = AppStyle::kBarHeight + (h - AppStyle::kBarHeight - size - 40) / 2;
    spinner_ = tinymd::CircularProgressIndicator<RGB>(tinymd::Bounds((w - size) / 2, y, size, size), 0.0f, true);
    screen.addWidget(spinner_);
    std::string book = intent_.isView() ? intent_.path : context_->lastDocument();
    loadingMessage_ = book.empty() ? std::string("Loading...") : "Opening " + path::fileName(book) + "...";
    loadingText_ = tinymd::Label<RGB>(tinymd::Bounds(16, y + size + 16, w - 32, 22),
                                      ellipsize(*context_->theme().typography.body, loadingMessage_, w - 32).c_str(),
                                      tinymd::TypographyRole::kBody);
    loadingText_.setAlign(tinymd::TextAlign::kCenter);
    screen.addWidget(loadingText_);
    screen.invalidate();
  }

  /// Opens the book (the one of the intent, else the last one) and starts the reader.
  void startReader(const Intent& intent) {
    AppContext& context = *context_;
    FileHandleSource source;
    source.file = &file_;
    source.cache = &cache_;
    doc_.reset(new Doc(source));
    std::string library = "/";
    const std::string last = context.lastDocument();
    if (intent.isView() && !intent.path.empty()) {
      openBook(intent.path);
      library = path::parent(intent.path);
    } else if (!last.empty() && openBook(last)) {
      library = path::parent(last);  // the book that was read last
    } else if (!intent.path.empty()) {
      library = intent.path;
    }
    makeReader(library);
    // immersive only for a book: the open dialog with the bars, like in the other apps
    if (bookPath_.empty() && context.isFullScreen()) context.setFullScreen(false);
  }

  /// Creates the reader for the open book (or the open dialog) on the app area.
  void makeReader(const std::string& library) {
    AppContext& context = *context_;
    reader_.reset(new Reader(context.board(), *doc_));
    reader_->libraryDir = library;
    reader_->listFiles = [this](const std::string& dir) { return listFiles(dir); };
    reader_->openBook = [this](const std::string& p) { return openBook(p); };
    reader_->onClose = [this]() { context_->finish(); };
    // the open dialog as in the other apps: modal over the app, "Open", Cancel
    reader_->modalFileDialog = true;
    reader_->fileDialogTitle = "Open";
    reader_->loadCachedCover = [this](const std::string& key, tinygpu::Surface<RGB>& cover) {
      return loadCover(key, cover);
    };
    reader_->storeCachedCover = [this](const std::string& key, const tinygpu::Surface<RGB>& cover) {
      storeCover(key, cover);
    };
    // a book opens again at its last page (also after a restart)
    reader_->loadPosition = [this](const std::string& key, tinymobi::ReadingPosition& pos) {
      return loadPosition(key, pos);
    };
    reader_->storePosition = [this](const std::string& key, const tinymobi::ReadingPosition& pos) {
      storePosition(key, pos);
    };
    // a double tap on the page switches the immersive mode: full screen without the bars (a single tap could be meant for a link)
    reader_->onDoubleTapPage = [this]() { context_->setFullScreen(!context_->isFullScreen()); };
    // the open dialog and the bookmarks with the fonts of the other dialogs
    reader_->setDialogTypography(systemTypography());
    reader_->begin();
    reader_->setTitleBarVisible(!context.isFullScreen());
    // a page swipe may take its time (and a busy loop notices the release later)
    reader_->app().gestures().swipeMaxDurationMs = 1000;
    // and a tap (e.g. on a folder of the open dialog) too: drawing a page takes a while
    reader_->app().gestures().tapMaxDurationMs = 500;
    // the look of the other apps: light or dark like the system, the title bar
    // in the primary color (black in dark mode)
    reader_->setDark(context.isDarkMode());
    styleTitleBar(*reader_, 0);
  }

  /// Immersive mode on or off: a new reader for the new size, on the same page.
  bool onFullScreenChanged(bool) override {
    if (!reader_) return false;  // still loading: restarted
    const std::vector<tinymobi::Position> starts = reader_->pageStarts();
    const uint32_t index = reader_->pageIndex();
    const bool cover = reader_->isCoverShown();
    const uint32_t firstNumber = reader_->firstPageNumber();
    const std::string library = reader_->libraryDir;
    reader_.reset();  // only one tinymd::App may exist
    makeReader(library);
    // the same pages with the same page numbers
    if (!bookPath_.empty()) reader_->restorePages(starts, index, cover, firstNumber);
    return true;
  }

  // ---- the cache of the decoded covers: a header and the pixels ----------------------

  struct CoverHeader {
    uint32_t magic, width, height, bookSize;
  };

  bool loadCover(const std::string& key, tinygpu::Surface<RGB>& cover) {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr || key.empty() || !file_) return false;
    std::unique_ptr<FileHandle> in = fs->open(coverCachePath(key));
    if (!in) return false;
    CoverHeader header;
    if (in->read(reinterpret_cast<uint8_t*>(&header), sizeof(header)) != sizeof(header)) return false;
    // a book that changed gets a new cover
    if (header.magic != kCoverMagic || header.width != cover.width() || header.height != cover.height() ||
        header.bookSize != file_->size() || in->size() != sizeof(header) + cover.size()) {
      return false;
    }
    return in->read(cover.data(), cover.size()) == cover.size();
  }

  void storeCover(const std::string& key, const tinygpu::Surface<RGB>& cover) {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr || key.empty() || !file_) return;
    fs->makeDirectory("/.tinyos");
    fs->makeDirectory(kCoverCache);
    const std::string p = coverCachePath(key);
    std::unique_ptr<FileHandle> out = fs->open(p, true);
    if (!out) return;
    const CoverHeader header{kCoverMagic, static_cast<uint32_t>(cover.width()), static_cast<uint32_t>(cover.height()),
                             file_->size()};
    const bool ok = out->write(reinterpret_cast<const uint8_t*>(&header), sizeof(header)) == sizeof(header) &&
                    out->write(cover.data(), cover.size()) == cover.size();
    out.reset();
    if (!ok) fs->remove(p);  // e.g. the storage is full: no half cover
  }

  // ---- the last reading position of each book: ReadingPosition::toBytes() -----------

  bool loadPosition(const std::string& key, tinymobi::ReadingPosition& pos) {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr || key.empty()) return false;
    std::unique_ptr<FileHandle> in = fs->open(positionPath(key));
    if (!in) return false;
    const uint32_t size = in->size();
    if (size == 0 || size > 16 + 8 * tinymobi::ReadingPosition::kMaxStarts) return false;
    std::vector<uint8_t> data(size);
    if (in->read(data.data(), data.size()) != data.size()) return false;
    return pos.fromBytes(data.data(), data.size());
  }

  void storePosition(const std::string& key, const tinymobi::ReadingPosition& pos) {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr || key.empty()) return;
    fs->makeDirectory("/.tinyos");
    fs->makeDirectory(kPositions);
    const std::string p = positionPath(key);
    const std::vector<uint8_t> data = pos.toBytes();
    std::unique_ptr<FileHandle> out = fs->open(p, true);
    if (!out) return;
    const bool ok = out->write(data.data(), data.size()) == data.size();
    out.reset();
    if (!ok) fs->remove(p);  // e.g. the storage is full: no half position
  }

  /// Colors the title bar like AppStyle if the reader supports it
  /// (MobiReaderApp::setTitleBarColors(), newer TinyMobi versions).
  template <class R>
  static auto styleTitleBar(R& reader, int) -> decltype(reader.setTitleBarColors(RGB(), RGB()), void()) {
    const Theme& theme = reader.app().screen().theme();
    if (AppStyle::isDark(theme)) {
      reader.setTitleBarColors(RGB::fromRGB(0, 0, 0), theme.colors.onSurface);
    } else {
      reader.setTitleBarColors(theme.colors.primary, theme.colors.onPrimary);
    }
  }
  template <class R>
  static void styleTitleBar(R&, long) {}

  std::vector<tinymd::FileEntry> listFiles(const std::string& dir) {
    std::vector<tinymd::FileEntry> result;
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr) return result;
    std::vector<FileInfo> entries;
    fs->list(dir, entries);
    for (const FileInfo& e : entries) result.push_back(tinymd::FileEntry{e.name, e.isDirectory});
    return result;
  }

  /// Opens a book; a book that is open stays open if the new one is not valid.
  bool openBook(const std::string& p) {
    FileSystem* fs = context_->fileSystem();
    if (fs == nullptr) return false;
    {
      // check the candidate with its own document first
      std::unique_ptr<FileHandle> candidate = fs->open(p);
      if (!candidate) return false;
      FileHandleSource source;
      source.file = &candidate;
      std::unique_ptr<Doc> check(new Doc(source));
      if (check->open() != tinymobi::Error::None) return false;
    }
    file_ = fs->open(p);
    cache_.clear();
    if (file_ && doc_->open() == tinymobi::Error::None) {
      bookPath_ = p;
      context_->rememberDocument(p);
      // a book chosen in the open dialog is read immersive (as at the start)
      if (reader_) context_->setFullScreen(true);
      return true;
    }
    // reopen the previous book
    file_.reset();
    cache_.clear();
    if (!bookPath_.empty()) {
      file_ = fs->open(bookPath_);
      doc_->open();
    }
    return false;
  }
};

}  // namespace tinyos
