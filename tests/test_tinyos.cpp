// Unit tests of TinyOS: they run headless on a board with an in-memory display
// and a scripted touch controller.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "TinyOS.h"
#include "TinyOS/Testing/MemoryBoard.h"

using namespace tinyos;

static int failures = 0;
static int checks = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    ++checks;                                                           \
    if (!(cond)) {                                                      \
      ++failures;                                                       \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
    }                                                                   \
  } while (0)

// ---- a test app that records what happens -----------------------------------------------

struct Log {
  std::vector<std::string> events;
  std::vector<tinygpu::Point> touches;
  size_t width = 0, height = 0;
};
static Log logbook;

class ProbeApp : public Application {
 public:
  explicit ProbeApp(const char* name, bool handleBack = false) : name_(name), handleBack_(handleBack) {}
  bool begin(AppContext& context, const Intent& intent) override {
    context_ = &context;
    logbook.events.push_back(std::string("begin ") + name_ + " " + intent.action + " " + intent.path + " " +
                             intent.data);
    logbook.width = context.board().width();
    logbook.height = context.board().height();
    data_ = intent.data;
    return true;
  }
  void update() override {
    tinygpu::TouchDriver* t = context_->board().touch();
    tinygpu::Point p;
    if (t->isTouched() && t->getPoint(p)) logbook.touches.push_back(p);
    ++updates_;
  }
  void end() override { logbook.events.push_back(std::string("end ") + name_); }
  bool onBack() override {
    if (handleBack_) {
      handleBack_ = false;  // handles the first back only
      logbook.events.push_back(std::string("back handled ") + name_);
      return true;
    }
    return false;
  }
  void saveState(Intent& intent) override { intent.data = "saved-" + name_ + "-" + std::to_string(updates_ > 0); }

 private:
  std::string name_;
  bool handleBack_;
  AppContext* context_ = nullptr;
  std::string data_;
  int updates_ = 0;
};

static bool same(RGB a, RGB b) { return !(a != b); }

static bool has(const std::string& event) {
  for (const std::string& e : logbook.events)
    if (e == event) return true;
  return false;
}

// ---- tests -----------------------------------------------------------------------------

static void testPath() {
  CHECK(path::fileName("/a/b/c.txt") == "c.txt");
  CHECK(path::fileName("c.txt") == "c.txt");
  CHECK(path::extension("/a/B.TXT") == ".txt");
  CHECK(path::extension("/a/.hidden") == "");
  CHECK(path::extension("/a/noext") == "");
  CHECK(path::parent("/a/b/c.txt") == "/a/b");
  CHECK(path::parent("/a") == "/");
  CHECK(path::parent("/") == "/");
  CHECK(path::parent("/a/b/") == "/a");
  CHECK(path::join("/", "x") == "/x");
  CHECK(path::join("/a", "x") == "/a/x");
  CHECK(path::join("/a/", "/x") == "/a/x");
  CHECK(path::matchesExtension("/x/book.MOBI", ".txt, .mobi"));
  CHECK(path::matchesExtension("/x/book.azw3", "mobi,azw3"));
  CHECK(!path::matchesExtension("/x/book.mobi", ".txt"));
  CHECK(!path::matchesExtension("/x/book", ".txt"));
  CHECK(path::formatSize(100) == "100 B");
  CHECK(path::formatSize(2048) == "2.0 KB");
}

static void testRegistry() {
  AppRegistry reg;
  reg.add("Editor", icons::editor, [] { return new ProbeApp("Editor"); }).setFileTypes(".txt,.md");
  reg.add("Reader", icons::book, [] { return new ProbeApp("Reader"); }).setFileTypes(".mobi").setColor(0x123456);
  reg.add("Hidden", nullptr, [] { return new ProbeApp("Hidden"); }).setHidden();
  CHECK(reg.size() == 3);
  CHECK(reg.find("Reader") != nullptr);
  CHECK(reg.find("Nope") == nullptr);
  CHECK(reg.findForFile("/a/b.MD")->name == "Editor");
  CHECK(reg.findForFile("/a/b.mobi")->name == "Reader");
  CHECK(reg.findForFile("/a/b.bin") == nullptr);
  reg.associate(".md", "Reader");  // explicit association wins
  CHECK(reg.findForFile("/a/b.md")->name == "Reader");
  CHECK(reg.findForFile("/a/b.txt")->name == "Editor");
  CHECK(reg.launcherApps().size() == 2);
  // replacing keeps the number of apps
  reg.add("Editor", icons::file, [] { return new ProbeApp("Editor2"); });
  CHECK(reg.size() == 3);
  CHECK(reg.find("Editor")->icon == icons::file);
  CHECK(reg.remove("Hidden"));
  CHECK(reg.size() == 2);
}

static void testPosixFileSystem() {
  char tmpl[] = "/tmp/tinyos-test-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  CHECK(fs.isDirectory("/"));
  CHECK(fs.makeDirectory("/docs"));
  CHECK(fs.writeText("/docs/b.txt", "hello"));
  CHECK(fs.writeText("/docs/A.txt", "world!"));
  CHECK(fs.makeDirectory("/docs/zfolder"));
  CHECK(fs.writeText("/docs/.hidden", "x"));
  std::string text;
  CHECK(fs.readText("/docs/b.txt", text) && text == "hello");
  bool truncated = false;
  CHECK(fs.readText("/docs/A.txt", text, 3, &truncated) && text == "wor" && truncated);
  std::vector<FileInfo> entries = fs.listSorted("/docs");
  CHECK(entries.size() == 3);
  if (entries.size() == 3) {
    CHECK(entries[0].name == "zfolder" && entries[0].isDirectory);
    CHECK(entries[1].name == "A.txt" && entries[1].size == 6);
    CHECK(entries[2].name == "b.txt");
  }
  CHECK(fs.listSorted("/docs", true).size() == 4);
  std::unique_ptr<FileHandle> f = fs.open("/docs/A.txt");
  CHECK(f && f->size() == 6 && f->seek(2) && f->position() == 2 && f->available() == 4);
  uint8_t buf[4];
  CHECK(f && f->read(buf, 4) == 4 && buf[0] == 'r');
  f.reset();
  CHECK(fs.open("/docs") == nullptr);  // a folder is not a file
  CHECK(fs.remove("/docs/b.txt"));
  CHECK(!fs.exists("/docs/b.txt"));
  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

static void step(TinyOS& os, int n = 1) {
  for (int i = 0; i < n; ++i) os.update();
}

static void tap(TinyOS& os, MemoryBoard& board, int16_t x, int16_t y) {
  board.script().press(x, y);
  step(os);
  board.script().release();
  step(os, TINYOS_TOUCH_RELEASE_POLLS);  // the release is noticed after this many polls
  step(os);  // the requested navigation runs at the start of the next update
}

static void testNavigation() {
  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); });
  os.registerApp("B", icons::file, [] { return new ProbeApp("B", true); }).setFileTypes(".bbb");
  os.registerApp("Full", icons::file, [] { return new ProbeApp("Full"); }).setFullScreen();
  CHECK(os.begin());
  step(os);
  CHECK(os.currentAppName() == TinyOS::kHome);
  CHECK(board.memory().writes > 0);

  // app area between the bars
  CHECK(os.launch("A"));
  step(os);
  CHECK(os.currentAppName() == "A");
  CHECK(logbook.width == 240 && logbook.height == 320 - TINYOS_STATUS_BAR_HEIGHT - TINYOS_NAV_BAR_HEIGHT);
  CHECK(os.backStackSize() == 0);  // home is not stacked
  CHECK(!os.launch("Unknown"));

  // open by document type: B is stacked on A
  CHECK(os.open("/docs/x.bbb"));
  CHECK(!os.open("/docs/x.zzz"));
  step(os);
  CHECK(os.currentAppName() == "B");
  CHECK(has("begin B view /docs/x.bbb "));
  CHECK(has("end A"));
  CHECK(os.backStackSize() == 1);

  // back: first handled by B, then B is closed and A restored with its saved state
  os.back();
  step(os);
  CHECK(has("back handled B"));
  CHECK(os.currentAppName() == "B");
  os.back();
  step(os);
  CHECK(os.currentAppName() == "A");
  CHECK(has("begin A main  saved-A-1"));
  CHECK(os.backStackSize() == 0);

  // recents: B, then A after going home
  os.home();
  step(os);
  CHECK(os.currentAppName() == TinyOS::kHome);
  CHECK(os.recents().size() == 2);
  if (os.recents().size() == 2) {
    CHECK(os.recents()[0].app == "A");
    CHECK(os.recents()[1].app == "B");
    CHECK(os.recents()[1].intent.path == "/docs/x.bbb");
  }

  // the recents button twice switches back to the last app
  os.showRecents();
  step(os);
  CHECK(os.currentAppName() == TinyOS::kRecents);
  os.showRecents();
  step(os);
  CHECK(os.currentAppName() == "A");

  // an app that cannot start: back to the app that launched it
  os.registerApp("Broken", icons::file, []() -> Application* { return nullptr; });
  os.launch("Broken");
  step(os);
  CHECK(os.currentAppName() == "A");
  CHECK(os.backStackSize() == 0);

  // back from the last app goes home
  os.finish();
  step(os);
  CHECK(os.currentAppName() == TinyOS::kHome);
  os.clearRecents();
  CHECK(os.recents().empty());
}

static void testTouchRouting() {
  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); });
  os.registerApp("Full", icons::file, [] { return new ProbeApp("Full"); }).setFullScreen();
  os.begin();
  step(os);
  os.launch("A");
  step(os);

  // a touch in the app area arrives in app coordinates
  board.script().press(100, 150);
  step(os);
  CHECK(!logbook.touches.empty());
  if (!logbook.touches.empty()) {
    CHECK(logbook.touches.back().x == 100);
    CHECK(logbook.touches.back().y == 150 - TINYOS_STATUS_BAR_HEIGHT);
  }
  // dragged into the navigation bar it stays with the app (clamped)
  board.script().press(100, 319);
  step(os);
  CHECK(logbook.touches.back().y == 320 - TINYOS_STATUS_BAR_HEIGHT - TINYOS_NAV_BAR_HEIGHT - 1);
  board.script().release();
  step(os, TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A");

  // one reading without a touch in the middle of a drag does not end it
  board.script().press(30, 100);
  step(os);
  board.script().press(50, 100);  // moving
  step(os);
  const size_t dragged = logbook.touches.size();
  board.script().release();  // the controller misses one reading
  step(os);
  CHECK(logbook.touches.size() == dragged + 1);  // the app still has the touch
  board.script().press(60, 100);
  step(os);
  CHECK(logbook.touches.size() == dragged + 2 && logbook.touches.back().x == 60);
  board.script().release();
  step(os, TINYOS_TOUCH_RELEASE_POLLS);
  step(os);
  // held for the polls before the release, then released
  CHECK(logbook.touches.size() == dragged + 2 + (TINYOS_TOUCH_RELEASE_POLLS - 1));
  // a touch that did not move (a tap) is released at once: the tap is not longer
  board.script().press(100, 100);
  step(os);
  const size_t tapped = logbook.touches.size();
  board.script().release();
  step(os);
  CHECK(logbook.touches.size() == tapped);

  // a touch that starts in the navigation bar is not given to the app
  const size_t before = logbook.touches.size();
  tap(os, board, 120, 320 - TINYOS_NAV_BAR_HEIGHT / 2);  // home button (middle)
  CHECK(logbook.touches.size() == before);
  CHECK(os.currentAppName() == TinyOS::kHome);

  // back button (left third)
  os.launch("A");
  step(os);
  tap(os, board, 20, 320 - 5);
  CHECK(os.currentAppName() == TinyOS::kHome);

  // a press that is released over another button does nothing
  os.launch("A");
  step(os);
  board.script().press(20, 315);
  step(os);
  board.script().press(220, 315);
  step(os);
  board.script().release();
  step(os, 1 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A");

  // full screen: the whole display, edge swipes for back and home
  os.launch("Full");
  step(os);
  CHECK(logbook.width == 240 && logbook.height == 320);
  board.script().press(120, 318);  // bottom edge
  step(os);
  board.script().press(120, 200);
  step(os);
  board.script().release();
  step(os, 1 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == TinyOS::kHome);

  os.launch("A");
  step(os);
  os.launch("Full");
  step(os);
  board.script().press(2, 150);  // left edge
  step(os);
  board.script().press(90, 150);
  step(os);
  board.script().release();
  step(os, 1 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A");
}

/// The date in the status bar: shown as soon as it is known (in the same
/// minute), and on narrow displays too (shorter, next to the time).
static void testStatusBarDate() {
  for (int w : {320, 240, 160}) {
    MemoryBoard board(w, 320);
    TinyOS os(board);
    bool hasDate = false;
    os.clock = [&hasDate](ClockTime& t) {
      t.hour = 9;
      t.minute = 41;
      t.weekday = 2;
      t.day = 1;
      t.month = 11;
      t.year = 2026;
      t.hasDate = hasDate;
      return true;
    };
    os.begin();
    step(os, 2);
    // the pixels between the time (about 50 pixels) and the right edge that are not the background
    auto drawn = [&]() {
      const RGB bg = board.memory().pixel(w - 1, 1);
      int n = 0;
      for (int y = 0; y < TINYOS_STATUS_BAR_HEIGHT; ++y)
        for (int x = 60; x < w - 30; ++x) n += same(board.memory().pixel(x, y), bg) ? 0 : 1;
      return n;
    };
    CHECK(drawn() == 0);  // no date yet
    hasDate = true;       // e.g. NTP: the same minute
    step(os, 2);
    CHECK(drawn() > 0);
  }
}

/// An app switches itself to full screen (and back) while it runs.
static void testRuntimeFullScreen() {
  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); });
  os.registerApp("B", icons::file, [] { return new ProbeApp("B"); });
  os.begin();
  step(os);
  os.launch("A");
  step(os, 2);
  CHECK(!os.isFullScreen() && logbook.height == 320 - TINYOS_STATUS_BAR_HEIGHT - TINYOS_NAV_BAR_HEIGHT);
  os.setFullScreen(true);
  CHECK(!os.isFullScreen());  // at the start of the next update
  step(os, 2);
  // ProbeApp does not adapt itself: it was restarted with its state, full size
  CHECK(os.isFullScreen() && logbook.width == 240 && logbook.height == 320);
  CHECK(has("begin A main  saved-A-1"));
  // the left edge belongs to the app: no back gesture
  board.script().press(2, 150);
  step(os);
  board.script().press(90, 150);
  step(os);
  board.script().release();
  step(os, 1 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A");
  // another app has its bars; A is full screen again when it is shown
  os.launch("B");
  step(os, 2);
  CHECK(!os.isFullScreen());
  os.back();
  step(os, 2);
  CHECK(os.currentAppName() == "A" && os.isFullScreen());
  // a swipe down from the top edge shows the bars again (a short one does not)
  board.script().press(120, 2);
  step(os);
  board.script().press(120, 2 + TINYOS_EDGE_SWIPE_DISTANCE / 2);
  step(os);
  board.script().release();
  step(os, 2 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A" && os.isFullScreen());
  board.script().press(120, 2);
  step(os);
  board.script().press(120, 2 + TINYOS_EDGE_SWIPE_DISTANCE + 10);
  step(os);
  board.script().release();
  step(os, 2 + TINYOS_TOUCH_RELEASE_POLLS);
  CHECK(os.currentAppName() == "A" && !os.isFullScreen());
  CHECK(logbook.height == 320 - TINYOS_STATUS_BAR_HEIGHT - TINYOS_NAV_BAR_HEIGHT);

  // AppInfo::setImmersive(): full screen from the first start, the bars on request
  os.registerApp("C", icons::file, [] { return new ProbeApp("C"); }).setImmersive();
  os.launch("C");
  step(os, 2);
  CHECK(os.currentAppName() == "C" && os.isFullScreen() && logbook.height == 320);
  os.setFullScreen(false);
  step(os, 2);
  CHECK(!os.isFullScreen());
  os.home();
  step(os, 2);
  os.launch("C");
  step(os, 2);
  CHECK(os.currentAppName() == "C" && !os.isFullScreen());  // as the app left it
}

static void testViewportDisplay() {
  MemoryBoard board(100, 200);
  board.begin();
  ViewportBoard viewport(board);
  viewport.setArea(0, 30, 100, 120);
  CHECK(viewport.width() == 100 && viewport.height() == 120);
  tinygpu::Surface<RGB> s(10, 10, tinygpu::FontRGB565);
  s.begin();
  s.clear(rgb(0xFF0000));
  viewport.display().writeData(s, 5, 7);
  CHECK(same(board.memory().pixel(5, 37), rgb(0xFF0000)));
  CHECK(!same(board.memory().pixel(5, 36), rgb(0xFF0000)));
}

/// The built-in apps on a real tinymd::App: the launcher draws its icons and a
/// tap on an icon starts the app.
static void testLauncher() {
  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); }).setColor(0x00FF00);
  os.begin();
  step(os, 3);
  CHECK(os.currentAppName() == TinyOS::kHome);
  // the first icon is in the first cell of the grid: find its tile color
  bool found = false;
  for (int y = TINYOS_STATUS_BAR_HEIGHT; y < 240 && !found; ++y)
    for (int x = 0; x < 80 && !found; ++x) found = same(board.memory().pixel(x, y), rgb(0x00FF00));
  CHECK(found);
  // tap on the tile
  int tx = -1, ty = -1;
  for (int y = TINYOS_STATUS_BAR_HEIGHT; y < 240 && tx < 0; ++y)
    for (int x = 0; x < 80 && tx < 0; ++x)
      if (same(board.memory().pixel(x, y), rgb(0x00FF00))) {
        tx = x + 10;
        ty = y + 10;
      }
  board.script().press(tx, ty);
  step(os);
  board.script().release();
  step(os, 4);  // the gesture detector reports the tap after the release
  CHECK(os.currentAppName() == "A");
}

/// A mouse for TinyOS::addInput(): a 4 x 4 magenta pointer, the button is the finger.
struct FakeMouse : public tinymd::InputExtension<RGB> {
  struct Touch : public tinygpu::TouchDriver {
    FakeMouse* owner = nullptr;
    tinygpu::TouchDriver* previous = nullptr;
    bool begin() override { return true; }
    bool isTouched() override { return owner->down || (previous != nullptr && previous->isTouched()); }
    bool getPoint(tinygpu::Point& p) override {
      if (!owner->down) return previous != nullptr && previous->getPoint(p);
      p.x = static_cast<int16_t>(owner->x);
      p.y = static_cast<int16_t>(owner->y);
      p.pressure = 255;
      return true;
    }
  };
  int32_t x = 100, y = 100, originY = -1;
  bool down = false, shown = true;
  int updates = 0;
  Touch touch_;
  FakeMouse() { touch_.owner = this; }
  bool update(uint32_t, tinymd::Screen<RGB>&, int32_t, int32_t) override {
    ++updates;
    return false;
  }
  void setScreenOrigin(int32_t, int32_t oy) override { originY = oy; }
  tinygpu::TouchDriver* touch(tinygpu::TouchDriver* previous) override {
    touch_.previous = previous;
    return &touch_;
  }
  bool overlayBounds(tinymd::Bounds& out) override {
    if (!shown) return false;
    out = tinymd::Bounds(x, y, 4, 4);
    return true;
  }
  void drawOverlay(tinygpu::ISurface<RGB>& t, int32_t ox, int32_t oy) override {
    for (int32_t j = 0; j < 4; ++j)
      for (int32_t i = 0; i < 4; ++i) {
        const int32_t px = x - ox + i, py = y - oy + j;
        if (px >= 0 && py >= 0 && px < static_cast<int32_t>(t.width()) && py < static_cast<int32_t>(t.height()))
          t.setPixel(px, py, RGB(255, 0, 255));
      }
  }
};

/// A mouse (addInput()): the pointer is drawn over the apps and the bars and
/// moves without leaving traces; a click is a tap, also on the bars.
static void testMouse() {
  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); }).setColor(0x00FF00);
  FakeMouse mouse;
  os.addInput(mouse);
  os.begin();
  step(os, 3);
  CHECK(mouse.updates > 0 && mouse.originY == TINYOS_STATUS_BAR_HEIGHT);
  const RGB magenta(255, 0, 255);
  CHECK(same(board.memory().pixel(101, 101), magenta));
  const RGB before = board.memory().pixel(60, 101);
  // moved: drawn at the new place, the old one shows the launcher again
  mouse.x = 60;
  step(os);
  CHECK(same(board.memory().pixel(61, 101), magenta));
  CHECK(!same(board.memory().pixel(101, 101), magenta));
  mouse.x = 160;
  step(os);
  CHECK(same(board.memory().pixel(60, 101), before));
  // over the status bar: drawn there too, and gone after it moves on
  mouse.x = 120;
  mouse.y = 4;
  step(os);
  CHECK(same(board.memory().pixel(121, 5), magenta));
  mouse.y = 100;
  step(os);
  CHECK(!same(board.memory().pixel(121, 5), magenta));
  // a click on the tile of A starts it
  int tx = -1, ty = -1;
  for (int yy = TINYOS_STATUS_BAR_HEIGHT; yy < 240 && tx < 0; ++yy)
    for (int xx = 0; xx < 80 && tx < 0; ++xx)
      if (same(board.memory().pixel(xx, yy), rgb(0x00FF00))) {
        tx = xx + 10;
        ty = yy + 10;
      }
  mouse.x = tx;
  mouse.y = ty;
  mouse.down = true;
  step(os);
  mouse.down = false;
  step(os, 4);
  CHECK(os.currentAppName() == "A");
  // a click on the home button of the navigation bar
  mouse.x = 120;
  mouse.y = 320 - TINYOS_NAV_BAR_HEIGHT / 2;
  mouse.down = true;
  step(os);
  mouse.down = false;
  step(os, TINYOS_TOUCH_RELEASE_POLLS + 2);
  CHECK(os.currentAppName() == TinyOS::kHome);
  // hidden: no pointer on the panel
  mouse.shown = false;
  step(os);
  CHECK(!same(board.memory().pixel(121, 320 - TINYOS_NAV_BAR_HEIGHT / 2 + 1), magenta));
}

/// The home screen keeps its scroll position when an app was opened from it.
static void testLauncherScroll() {
  MemoryBoard board(240, 320);
  TinyOS os(board);
  for (int i = 0; i < 30; ++i) {
    const std::string name = "App" + std::to_string(i);
    os.registerApp(name.c_str(), icons::file, [] { return new ProbeApp("P"); });
  }
  os.begin();
  step(os, 2);
  LauncherApp* home = dynamic_cast<LauncherApp*>(os.currentApp());
  CHECK(home != nullptr);
  if (home == nullptr) return;
  home->setScrollOffset(120);
  step(os, 2);
  CHECK(home->scrollOffset() == 120);
  os.launch("App3");
  step(os, 2);
  CHECK(os.currentAppName() == "App3");
  os.back();
  step(os, 2);
  home = dynamic_cast<LauncherApp*>(os.currentApp());
  CHECK(home != nullptr && home->scrollOffset() == 120);
  os.launch("App4");
  step(os, 2);
  os.home();
  step(os, 2);
  home = dynamic_cast<LauncherApp*>(os.currentApp());
  CHECK(home != nullptr && home->scrollOffset() == 120);
}

/// The file browser opens a text file in the editor; back returns to the
/// folder; the editor saves new documents; dark mode restarts the app.
static void testBuiltInApps() {
  char tmpl[] = "/tmp/tinyos-apps-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  fs.makeDirectory("/sub");
  fs.writeText("/notes.txt", "hello");
  fs.writeText("/data.xyz", "?");

  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  EditorApp::install(os);
  FileBrowserApp::install(os);
  SettingsApp::install(os);
  os.begin();
  step(os);

  os.launch(FileBrowserApp::kName);
  step(os, 2);
  FileBrowserApp* files = dynamic_cast<FileBrowserApp*>(os.currentApp());
  CHECK(files != nullptr);
  if (files != nullptr) {
    CHECK(files->folder() == "/");
    CHECK(files->entryCount() == 3);  // sub, data.xyz, notes.txt
  }

  // tap the third row (notes.txt): rows of 56 pixels below the 48 pixel app bar
  const int16_t rowY = TINYOS_STATUS_BAR_HEIGHT + 48 + 2 * 56 + 28;
  board.script().press(100, rowY);
  step(os);
  board.script().release();
  step(os, 4);
  CHECK(os.currentAppName() == EditorApp::kName);
  EditorApp* editor = dynamic_cast<EditorApp*>(os.currentApp());
  CHECK(editor != nullptr && editor->text() == "hello" && editor->path() == "/notes.txt");

  // back: the file browser again
  os.back();
  step(os, 2);
  CHECK(os.currentAppName() == FileBrowserApp::kName);

  // open a sub folder by tapping it, then back goes up
  board.script().press(100, TINYOS_STATUS_BAR_HEIGHT + 48 + 28);
  step(os);
  board.script().release();
  step(os, 4);
  files = dynamic_cast<FileBrowserApp*>(os.currentApp());
  CHECK(files != nullptr && files->folder() == "/sub");
  os.back();
  step(os, 2);
  files = dynamic_cast<FileBrowserApp*>(os.currentApp());
  CHECK(files != nullptr && files->folder() == "/");
  CHECK(os.currentAppName() == FileBrowserApp::kName);

  // a new document is saved as note-1.txt in the folder
  os.launch(EditorApp::kName, Intent::create("/sub"));
  step(os, 2);
  editor = dynamic_cast<EditorApp*>(os.currentApp());
  CHECK(editor != nullptr && editor->path().empty());
  if (editor != nullptr) {
    CHECK(!editor->save());  // a new document: asks for the name first
    CHECK(editor->isAskingForName());
    CHECK(editor->saveAs("my notes"));  // ".txt" is added
    CHECK(editor->path() == "/sub/my notes.txt");
    CHECK(!editor->isAskingForName());
    CHECK(!editor->saveAs(" "));  // not a valid name
    CHECK(!editor->saveAs("a/b"));
  }
  CHECK(fs.exists("/sub/my notes.txt"));

  // dark mode restarts the settings app
  os.launch(SettingsApp::kName);
  step(os, 2);
  os.setDarkMode(true);
  step(os, 2);
  CHECK(os.isDarkMode());
  CHECK(os.currentAppName() == SettingsApp::kName);

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// The menu of the editor, used with taps (240 x 320: the app area starts at y 24).
static void testEditorMenu() {
  char tmpl[] = "/tmp/tinyos-editor-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  fs.writeText("/notes.txt", "hello");
  fs.makeDirectory("/sub");

  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  EditorApp::install(os);
  FileBrowserApp::install(os);
  os.begin();
  step(os);
  const int16_t top = TINYOS_STATUS_BAR_HEIGHT;
  // the menu button is at the right of the app bar; the menu items are 44 pixels high below it
  auto menu = [&](int item) {
    board.tap(os, 216, top + 24);
    board.tap(os, 156, top + 48 + item * 44 + 22);
  };

  // Save as on a file: the form with its name; the check mark (where the menu button was) saves
  os.open("/notes.txt");
  step(os, 2);
  EditorApp* editor = dynamic_cast<EditorApp*>(os.currentApp());
  CHECK(editor != nullptr);
  if (editor == nullptr) return;
  menu(3);
  CHECK(editor->isAskingForName());
  board.tap(os, 216, top + 24);
  CHECK(!editor->isAskingForName());
  CHECK(editor->path() == "/notes.txt");

  // the cross (left in the app bar) cancels
  menu(3);
  CHECK(editor->isAskingForName());
  board.tap(os, 24, top + 24);
  CHECK(!editor->isAskingForName());

  // Save of a new document asks for the name: the suggestion is note-1.txt
  os.launch(EditorApp::kName, Intent::create("/sub"));
  step(os, 2);
  editor = dynamic_cast<EditorApp*>(os.currentApp());
  CHECK(editor != nullptr && editor->path().empty());
  if (editor == nullptr) return;
  menu(2);
  CHECK(editor->isAskingForName());
  board.tap(os, 216, top + 24);
  CHECK(editor->path() == "/sub/note-1.txt");
  CHECK(fs.exists("/sub/note-1.txt"));

  // Exit with a change asks to save; Discard leaves the file as it was
  os.open("/notes.txt");
  step(os, 2);
  editor = dynamic_cast<EditorApp*>(os.currentApp());
  if (editor == nullptr) return;
  board.tap(os, 120, top + 80);         // the text: shows the keyboard (bottom 140 pixels)
  board.tap(os, 33, top + 260 - 126);   // "1" in the top row of the keyboard
  CHECK(editor->isModified());
  menu(4);
  CHECK(os.currentAppName() == EditorApp::kName);  // the question is shown
  board.tap(os, 70, top + 55 + 150 - 30);          // Discard
  step(os, 2);
  // closed: back to the editor that opened it (the new document)
  editor = dynamic_cast<EditorApp*>(os.currentApp());
  CHECK(editor != nullptr && editor->path() == "/sub/note-1.txt");
  std::string text;
  CHECK(fs.readText("/notes.txt", text) && text == "hello");

  // New: an empty document in the same folder; with a change it asks first
  os.open("/notes.txt");
  step(os, 2);
  editor = dynamic_cast<EditorApp*>(os.currentApp());
  if (editor == nullptr) return;
  menu(0);
  CHECK(editor->path().empty() && editor->text().empty() && editor->folder() == "/");
  board.tap(os, 120, top + 80);        // the keyboard
  board.tap(os, 33, top + 260 - 126);  // "1"
  CHECK(editor->isModified());
  menu(0);
  CHECK(editor->isModified());          // the question is shown
  board.tap(os, 70, top + 55 + 150 - 30);  // Discard
  CHECK(!editor->isModified() && editor->text().empty() && editor->path().empty());

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// Settings: JSON round trip, invalid files, dark mode and the last document of an app.
static void testSettings() {
  char tmpl[] = "/tmp/tinyos-settings-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);

  Settings settings;
  CHECK(!settings.begin(&fs));  // no file yet
  settings.set("E-Book", Settings::kLastDocument, "/Books/a \"quoted\" book.mobi");
  settings.set("Images", Settings::kLastDocument, "/Pictures/caf\xc3\xa9\\x.bmp");  // UTF-8 and a backslash
  settings.setDarkMode(true);
  CHECK(fs.exists("/.tinyos/settings.json"));  // saved at once, folder created

  Settings reread;
  CHECK(reread.begin(&fs));
  CHECK(reread.get("E-Book", Settings::kLastDocument) == "/Books/a \"quoted\" book.mobi");
  CHECK(reread.get("Images", Settings::kLastDocument) == "/Pictures/caf\xc3\xa9\\x.bmp");
  CHECK(reread.get("Music", Settings::kLastDocument, "none") == "none");
  CHECK(reread.hasDarkMode() && reread.darkMode());
  CHECK(reread.size() == 2);
  // replacing a value keeps one entry
  reread.set("E-Book", Settings::kLastDocument, "/Books/b.mobi");
  CHECK(reread.size() == 2);

  // an invalid file: empty settings
  fs.writeText("/.tinyos/settings.json", "{\"darkMode\": tru");
  Settings broken;
  CHECK(!broken.begin(&fs));
  CHECK(broken.size() == 0);

  // through the OS: dark mode is kept, apps get back their last document
  fs.writeText("/.tinyos/settings.json", "{}");
  fs.makeDirectory("/Pictures");
  {
    MemoryBoard board(240, 320);
    TinyOS os(board);
    os.setFileSystem(fs);
    os.registerApp("Viewer", icons::image, [] { return new ProbeApp("Viewer"); }).setFileTypes(".bmp");
    os.begin();
    step(os);
    CHECK(!os.isDarkMode());
    os.setDarkMode(true);
    os.open("/Pictures/x.bmp");
    step(os, 2);
    CHECK(os.appName() == "Viewer");
    os.rememberDocument("/Pictures/x.bmp");
  }
  {
    MemoryBoard board(240, 320);
    TinyOS os(board);
    os.setFileSystem(fs);
    os.registerApp("Viewer", icons::image, [] { return new ProbeApp("Viewer"); }).setFileTypes(".bmp");
    os.begin(false);  // the stored dark mode wins
    step(os);
    CHECK(os.isDarkMode());
    os.launch("Viewer");
    step(os, 2);
    CHECK(os.lastDocument() == "/Pictures/x.bmp");
  }

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// Files: select entries and delete them (folders with their content).
static void testFileDelete() {
  char tmpl[] = "/tmp/tinyos-delete-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  fs.makeDirectory("/del");
  fs.writeText("/del/a.txt", "a");
  fs.writeText("/del/keep.txt", "k");
  fs.makeDirectory("/del/sub");
  fs.makeDirectory("/del/sub/deeper");
  fs.writeText("/del/sub/b.txt", "b");
  fs.writeText("/del/sub/deeper/c.txt", "c");
  CHECK(!fs.removeAll("/"));  // never the whole storage

  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  FileBrowserApp::install(os);
  os.begin();
  step(os);
  os.launch(FileBrowserApp::kName, Intent(kActionMain, "/del"));
  step(os, 2);
  FileBrowserApp* files = dynamic_cast<FileBrowserApp*>(os.currentApp());
  CHECK(files != nullptr && files->entryCount() == 3);  // sub, a.txt, keep.txt
  if (files == nullptr) return;
  CHECK(files->select("sub") && files->select("a.txt"));
  CHECK(files->isSelecting() && files->selectedCount() == 2);
  // back ends the selection
  os.back();
  step(os);
  CHECK(!files->isSelecting() && files->selectedCount() == 0);
  CHECK(os.currentAppName() == FileBrowserApp::kName);

  // a tap while selecting selects the row: rows of 56 pixels below the bar (56) and the gap (8)
  files->select("sub");
  board.tap(os, 120, TINYOS_STATUS_BAR_HEIGHT + 64 + 56 + 28);  // a.txt
  CHECK(files->selectedCount() == 2);
  CHECK(files->deleteSelected() == 2);
  step(os, 2);
  CHECK(!fs.exists("/del/sub") && !fs.exists("/del/a.txt"));
  CHECK(fs.exists("/del/keep.txt"));
  CHECK(files->entryCount() == 1);

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// The to-do list: JSON round trip, the app with taps, kept after a restart.
static void testTodo() {
  char tmpl[] = "/tmp/tinyos-todo-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);

  TodoList list;
  CHECK(!list.begin(&fs));  // no file yet
  list.add("Buy milk");
  list.add("Say \"hi\" to Bob \\o/");
  list.setDone(0, true);
  TodoList reread;
  CHECK(reread.begin(&fs));
  CHECK(reread.size() == 2 && reread.doneCount() == 1);
  if (reread.size() == 2) {
    CHECK(reread.items()[0].text == "Buy milk" && reread.items()[0].done);
    CHECK(reread.items()[1].text == "Say \"hi\" to Bob \\o/" && !reread.items()[1].done);
  }
  CHECK(reread.clearDone() == 1 && reread.size() == 1);

  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  TodoApp::install(os);
  os.begin();
  step(os);
  os.launch(TodoApp::kName);
  step(os, 2);
  TodoApp* todo = dynamic_cast<TodoApp*>(os.currentApp());
  CHECK(todo != nullptr);
  if (todo == nullptr) return;
  CHECK(todo->list().size() == 1);  // read from the file
  CHECK(todo->add("Write tests"));
  CHECK(!todo->add("   "));
  step(os, 2);
  // a tap on the second task (cards of 56 pixels below the bar and the gap) marks it done
  board.tap(os, 120, TINYOS_STATUS_BAR_HEIGHT + 64 + 56 + 28);
  CHECK(todo->list().items()[1].done);
  // the + button opens the form; back cancels it
  board.tap(os, 240 - 44, 320 - TINYOS_NAV_BAR_HEIGHT - 44);
  CHECK(todo->isAdding());
  os.back();
  step(os);
  CHECK(!todo->isAdding());

  TodoList saved;
  CHECK(saved.begin(&fs) && saved.size() == 2 && saved.items()[1].done);

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// Settings: the WiFi row opens the WiFi page; the system information.
static void testSettingsApp() {
  MemoryBoard board(320, 480);
  TinyOS os(board);
  tinymd::SimulatedWifi wifi;
  wifi.scanMs = 0;
  wifi.connectMs = 0;
  os.setWifi(wifi);
  SettingsApp::install(os);
  os.begin();
  step(os);
  os.launch(SettingsApp::kName);
  step(os, 3);
  SettingsApp* settings = dynamic_cast<SettingsApp*>(os.currentApp());
  CHECK(settings != nullptr);
  if (settings == nullptr) return;
  CHECK(settings->wifiText() == "Not connected");
  // About (the third item of the menu): the system information
  settings->showMenu();
  step(os, 2);
  board.tap(os, 320 - 84, TINYOS_STATUS_BAR_HEIGHT + 56 + 2 * 44 + 22);
  step(os, 3);
  CHECK(os.currentAppName() == AboutApp::kName);
  AboutApp* about = dynamic_cast<AboutApp*>(os.currentApp());
  CHECK(about != nullptr);
  if (about == nullptr) return;
  bool hasUptime = false, hasCpu = false, hasDisplay = false;
  for (const SystemInfo::Line& line : about->info()) {
    hasUptime |= line.first == "Uptime";
    hasCpu |= line.first == "CPU";
    hasDisplay |= line.first == "Display" && line.second.find("320 x 480") == 0;
  }
  CHECK(hasUptime && hasCpu && hasDisplay);
  os.back();
  step(os, 3);
  CHECK(os.currentAppName() == SettingsApp::kName);
  settings = dynamic_cast<SettingsApp*>(os.currentApp());
  if (settings == nullptr) return;
  // the WiFi row (second card: bar 56 + gap 8 + one row of 56)
  board.tap(os, 160, TINYOS_STATUS_BAR_HEIGHT + 64 + 56 + 28);
  step(os, 2);
  CHECK(os.currentAppName() == TinyOS::kWifi);
  // connected (e.g. by the page): back to Settings, which shows it
  wifi.connect("HomeNetwork", "demo");
  CHECK(wifi.state() == tinymd::WifiControl::State::kConnected);
  os.back();
  step(os, 3);
  CHECK(os.currentAppName() == SettingsApp::kName);
  settings = dynamic_cast<SettingsApp*>(os.currentApp());
  CHECK(settings != nullptr && settings->wifiText().find("Connected to HomeNetwork") == 0);

  // the time zone row (third card) opens the list; a zone is selected there
  board.tap(os, 160, TINYOS_STATUS_BAR_HEIGHT + 64 + 2 * 56 + 28);
  step(os, 2);
  CHECK(os.currentAppName() == TimeZoneApp::kName);
  TimeZoneApp* zones = dynamic_cast<TimeZoneApp*>(os.currentApp());
  CHECK(zones != nullptr);
  if (zones == nullptr) return;
  size_t count = 0;
  const TimeZone* list = timeZones(count);
  CHECK(zones->rowCount() == count);
  size_t tokyo = 0;
  while (tokyo < count && std::string(list[tokyo].name) != "Asia/Tokyo") ++tokyo;
  zones->select(tokyo);
  step(os, 3);
  CHECK(os.currentAppName() == SettingsApp::kName);
  CHECK(os.timeZone() == "Asia/Tokyo");
  CHECK(utcOffsetText() == "UTC+09:00");
  settings = dynamic_cast<SettingsApp*>(os.currentApp());
  CHECK(settings != nullptr && settings->timeZoneText() == "Tokyo (UTC+09:00)");
  CHECK(!os.setTimeZone("Nowhere/Unknown") && os.timeZone() == "Asia/Tokyo");
}

/// The time zone is stored in the settings and applied again by begin().
static void testTimeZone() {
  char tmpl[] = "/tmp/tinyos-zone-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  CHECK(findTimeZone("Europe/Zurich") != nullptr && findTimeZone("Mars/Base") == nullptr);
  {
    MemoryBoard board(240, 320);
    TinyOS os(board);
    os.setFileSystem(fs);
    os.begin();
    std::string changed;
    os.onTimeZoneChanged = [&changed](const std::string& name) { changed = name; };
    CHECK(os.setTimeZone("America/New_York"));
    CHECK(changed == "America/New_York");
  }
  applyTimeZone("UTC");
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  std::string restored;
  os.onTimeZoneChanged = [&restored](const std::string& name) { restored = name; };
  os.begin();
  CHECK(os.timeZone() == "America/New_York" && restored == "America/New_York");
  // a winter date: UTC-5
  CHECK(utcOffsetText(1767225600) == "UTC-05:00");  // 2026-01-01 00:00 UTC
  ClockTime t;
  clockFromUtc(1767225600, t);
  CHECK(t.year == 2025 && t.month == 11 && t.day == 31 && t.hour == 19);
  // back to the zone of the computer for the other tests
  unsetenv("TZ");
  tzset();
}

/// Calendar: dates, the agenda as JSON, the app with taps and swipes.
static void testCalendar() {
  // dates
  CHECK((Date{2026, 11, 30}.weekday() == 0));  // a Monday
  CHECK((Date{2024, 2, 29}.weekday() == 3));   // a Thursday
  CHECK(Date::daysInMonth(2024, 2) == 29 && Date::daysInMonth(2026, 2) == 28 && Date::daysInMonth(2000, 2) == 29 &&
        Date::daysInMonth(1900, 2) == 28);
  CHECK((Date{2026, 12, 15}.addMonths(1) == Date{2027, 1, 1}));
  CHECK((Date{2026, 1, 15}.addMonths(-1) == Date{2025, 12, 1}));
  Date parsed;
  CHECK(Date::parse("2026-11-30", parsed) && parsed.iso() == "2026-11-30" && parsed.text() == "Mon, 30 Nov 2026");
  CHECK(!Date::parse("2026-02-30", parsed) && !Date::parse("x", parsed));
  std::string t;
  CHECK(Agenda::normalizeTime("9:5", t) && t == "09:05");
  CHECK(Agenda::normalizeTime(" ", t) && t.empty());
  CHECK(!Agenda::normalizeTime("25:00", t) && !Agenda::normalizeTime("noon", t));

  char tmpl[] = "/tmp/tinyos-calendar-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  Agenda agenda;
  CHECK(!agenda.begin(&fs));
  agenda.add(Date{2026, 11, 30}, "14:00", "Meeting \"Q4\"");
  agenda.add(Date{2026, 11, 30}, "09:30", "Dentist");
  agenda.add(Date{2026, 11, 30}, "", "Birthday");
  agenda.add(Date{2026, 12, 24}, "18:00", "Dinner");
  Agenda reread;
  CHECK(reread.begin(&fs) && reread.size() == 4);
  std::vector<Agenda::Event> day = reread.on(Date{2026, 11, 30});
  CHECK(day.size() == 3);
  if (day.size() == 3) {
    CHECK(day[0].title == "Birthday" && day[0].time.empty());  // all day first
    CHECK(day[1].title == "Dentist" && day[2].title == "Meeting \"Q4\"");
  }
  CHECK(reread.hasEvents(Date{2026, 12, 24}) && !reread.hasEvents(Date{2026, 12, 25}));

  // the app: the month of 2026-11; tap the 24th of December after a swipe
  MemoryBoard board(320, 480);
  TinyOS os(board);
  os.setFileSystem(fs);
  os.clock = [](ClockTime& c) {
    c.year = 2026;
    c.month = 10;  // November
    c.day = 30;
    c.weekday = 1;
    c.hour = 10;
    c.hasDate = true;
    return true;
  };
  CalendarApp::install(os);
  os.begin();
  step(os);
  os.launch(CalendarApp::kName);
  step(os, 2);
  CalendarApp* cal = dynamic_cast<CalendarApp*>(os.currentApp());
  CHECK(cal != nullptr);
  if (cal == nullptr) return;
  CHECK((cal->selected() == Date{2026, 11, 30}));
  cal->changeMonth(1);
  step(os, 2);
  CHECK((cal->shownMonth() == Date{2026, 12, 1}));
  // December 2026 starts on a Tuesday: the 24th is in row 3, column 3 (Thursday)
  // grid: below the bar (56) and the month header (40), weekday names 18 pixels
  const int32_t cellW = 320 / 7;
  const int32_t gridTop = TINYOS_STATUS_BAR_HEIGHT + 56 + 40 + MonthWidget::kHeaderHeight;
  int32_t cellH = (420 - 96 - MonthWidget::kHeaderHeight - (26 + 2 * 56)) / 6;
  if (cellH > 36) cellH = 36;
  board.tap(os, static_cast<int16_t>(3 * cellW + cellW / 2), static_cast<int16_t>(gridTop + 3 * cellH + cellH / 2));
  step(os, 2);
  CHECK((cal->selected() == Date{2026, 12, 24}));
  CHECK(cal->add("Presents", "8:00"));
  CHECK(!cal->add("No time", "26:00"));
  CHECK(!cal->add(" ", ""));
  Agenda saved;
  CHECK(saved.begin(&fs) && saved.on(Date{2026, 12, 24}).size() == 2);

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

static ClockTime at(int weekday, int hour, int minute) {
  ClockTime t;
  t.weekday = weekday;  // 0 = Sunday
  t.day = 10 + weekday;
  t.month = 10;
  t.year = 2026;
  t.hour = hour;
  t.minute = minute;
  t.hasDate = true;
  return t;
}

/// The alarm clock: alarms, snooze, timer, stopwatch, JSON; ringing in the OS.
static void testAlarmClock() {
  int hour = -1, minute = -1;
  CHECK(AlarmClock::parseTime("7:05", hour, minute) && hour == 7 && minute == 5);
  CHECK(!AlarmClock::parseTime("24:00", hour, minute) && !AlarmClock::parseTime("x", hour, minute));
  CHECK(AlarmClock::formatTimer(5 * 60000) == "05:00" && AlarmClock::formatTimer(1) == "00:01");
  CHECK(AlarmClock::formatStopwatch(62340) == "01:02.34");

  char tmpl[] = "/tmp/tinyos-alarm-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);

  AlarmClock clock;
  int rings = 0, soundOn = 0;
  clock.onRingStarted = [&rings]() { ++rings; };
  clock.onRing = [&soundOn](bool on) { soundOn += on ? 1 : -1; };
  CHECK(!clock.begin(&fs));
  Alarm weekdays;
  weekdays.hour = 7;
  weekdays.minute = 30;
  weekdays.days = Alarm::kWeekdays;
  weekdays.label = "Work";
  clock.add(weekdays);
  Alarm once;
  once.hour = 9;
  once.minute = 0;
  clock.add(once);
  CHECK(clock.nextAlarmText(at(1, 6, 0)) == "Today 07:30");    // Monday morning
  CHECK(clock.nextAlarmText(at(5, 10, 0)) == "Tomorrow 09:00");  // Friday after both
  clock.check(at(6, 7, 29), 0);  // Saturday: the first check only remembers the minute
  clock.check(at(6, 7, 30), 0);
  CHECK(rings == 0);  // weekdays only
  clock.check(at(1, 7, 29), 0);
  clock.check(at(1, 7, 30), 0);  // Monday
  CHECK(rings == 1 && clock.ringing() == AlarmClock::Ring::kAlarm && clock.ringText() == "07:30  Work" && soundOn == 1);
  clock.check(at(1, 7, 30), 100);  // the same minute: not again
  CHECK(rings == 1);
  clock.snooze(1000, 10);
  CHECK(clock.ringing() == AlarmClock::Ring::kNone && soundOn == 0 && clock.isSnoozing());
  clock.check(at(1, 7, 35), 1000 + 9 * 60000);
  CHECK(rings == 1);
  clock.check(at(1, 7, 40), 1000 + 10 * 60000);
  CHECK(rings == 2 && clock.ringing() == AlarmClock::Ring::kAlarm);
  clock.stop();
  clock.check(at(1, 9, 0), 2000000);  // the alarm without repeat: rings, then off
  CHECK(rings == 3 && !clock.alarms()[1].enabled);
  clock.stop();

  // the timer
  clock.setTimer(3000);
  clock.startTimer(10000);
  CHECK(clock.isTimerRunning() && clock.timerRemainingMs(11000) == 2000);
  clock.pauseTimer(11000);
  CHECK(!clock.isTimerRunning() && clock.timerRemainingMs(50000) == 2000);
  clock.startTimer(60000);
  clock.check(at(1, 10, 0), 61999);
  CHECK(clock.ringing() == AlarmClock::Ring::kNone);
  clock.check(at(1, 10, 0), 62000);
  CHECK(clock.ringing() == AlarmClock::Ring::kTimer && clock.ringText() == "Timer" && !clock.isTimerRunning());
  CHECK(clock.timerRemainingMs(70000) == 3000);  // ready again
  clock.stop();

  // the stopwatch
  clock.startStopwatch(1000);
  clock.lap(3000);
  clock.lap(4500);
  clock.stopStopwatch(5000);
  CHECK(clock.stopwatchMs(9000) == 4000 && clock.laps().size() == 2 && clock.laps()[1] == 3500);
  clock.resetStopwatch();
  CHECK(clock.stopwatchMs(9000) == 0 && clock.laps().empty());

  // the alarms are kept
  AlarmClock reread;
  CHECK(reread.begin(&fs) && reread.alarms().size() == 2);
  if (reread.alarms().size() == 2) {
    CHECK(reread.alarms()[0].hour == 7 && reread.alarms()[0].minute == 30 &&
          reread.alarms()[0].days == Alarm::kWeekdays && reread.alarms()[0].label == "Work" &&
          reread.alarms()[0].enabled);
    CHECK(!reread.alarms()[1].enabled && reread.alarms()[1].days == Alarm::kOnce);
  }

  // in the OS: the ringing screen over the app on the screen; Stop goes back
  MemoryBoard board(240, 320);
  TinyOS os(board);
  os.setFileSystem(fs);
  static ClockTime fake = at(1, 7, 28);
  os.clock = [](ClockTime& t) {
    t = fake;
    return true;
  };
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); });
  ClockApp::install(os);
  os.begin();
  step(os);
  os.launch("A");
  step(os, 2);
  fake = at(1, 7, 29);
  usleep(250000);  // the service checks every 200 ms
  step(os, 2);
  fake = at(1, 7, 30);
  usleep(250000);
  step(os, 3);
  CHECK(os.currentAppName() == RingingApp::kName);
  CHECK(AlarmClock::instance().ringing() == AlarmClock::Ring::kAlarm);
  // Stop (the filled button, 140 pixels above the bottom of the full screen)
  board.tap(os, 120, 320 - 140 + 24);
  step(os, 2);
  CHECK(AlarmClock::instance().ringing() == AlarmClock::Ring::kNone);
  CHECK(os.currentAppName() == "A");

  // during a phone call (Interruption) the ringing screen waits for its end
  Interruption::begin();
  AlarmClock::instance().setTimer(100);
  AlarmClock::instance().startTimer(millisNow());
  usleep(250000);
  step(os, 3);
  CHECK(AlarmClock::instance().ringing() == AlarmClock::Ring::kTimer);
  CHECK(os.currentAppName() == "A");
  Interruption::end();
  usleep(250000);
  step(os, 3);
  CHECK(os.currentAppName() == RingingApp::kName);
  AlarmClock::instance().stop();
  step(os, 2);

  std::string cmd = std::string("rm -rf ") + dir;
  CHECK(system(cmd.c_str()) == 0);
}

/// Power saving: screen off when idle, sleeps limited by the next event,
/// the waking touch is swallowed, wake locks, a timer wakes the device.
static void testPowerSaving() {
  // the time until the next alarm, to the second
  {
    AlarmClock clock;
    Alarm a;
    a.hour = 7;
    a.minute = 30;
    a.days = Alarm::kDaily;
    clock.add(a);
    ClockTime t = at(1, 7, 29);
    t.second = 30;
    CHECK(clock.msUntilNextEvent(t, 0) == 30000);
    clock.setTimer(5000);
    clock.startTimer(0);
    CHECK(clock.msUntilNextEvent(t, 1000) == 4000);
  }

  logbook = Log();
  MemoryBoard board(240, 320);
  TinyOS os(board);
  std::vector<uint32_t> sleeps;
  std::vector<bool> screen;
  os.setSleep([&sleeps](uint32_t ms) { sleeps.push_back(ms); }, 100, 250);
  os.onScreen = [&screen](bool on) { screen.push_back(on); };
  bool lock = false;
  os.addWakeLock([&lock]() { return lock; });
  os.registerApp("A", icons::file, [] { return new ProbeApp("A"); });
  ClockApp::install(os);
  AlarmClock::instance().stop();
  AlarmClock::instance().resetTimer();
  os.begin();
  step(os);
  os.launch("A");
  step(os, 2);
  CHECK(os.isScreenOn());
  usleep(150000);
  step(os);
  CHECK(!os.isScreenOn() && screen.size() == 1 && !screen.back());
  step(os);
  CHECK(!sleeps.empty() && sleeps.back() <= 250);

  // a running timer limits the sleep
  AlarmClock::instance().setTimer(120);
  AlarmClock::instance().startTimer(millisNow());
  step(os);
  CHECK(sleeps.back() <= 120);

  // the timer rings: the screen is switched on, the ringing screen is shown
  for (int i = 0; i < 40 && AlarmClock::instance().ringing() == AlarmClock::Ring::kNone; ++i) {
    usleep(20000);
    step(os);
  }
  step(os, 2);
  CHECK(os.isScreenOn() && screen.back());
  CHECK(os.currentAppName() == RingingApp::kName);
  AlarmClock::instance().stop();
  step(os, 3);
  CHECK(os.currentAppName() == "A");

  // asleep again; the waking touch does not reach the app
  usleep(150000);
  step(os);
  CHECK(!os.isScreenOn());
  const size_t touches = logbook.touches.size();
  board.script().press(100, 150);
  step(os);
  CHECK(os.isScreenOn());
  step(os);
  board.script().release();
  step(os);
  CHECK(logbook.touches.size() == touches);

  // a wake lock keeps the screen on
  lock = true;
  usleep(150000);
  step(os, 2);
  CHECK(os.isScreenOn());
  lock = false;
  usleep(150000);
  step(os);
  CHECK(!os.isScreenOn());
}

/// Settings > Sleep and Shutdown (the menu of the app bar).
static void testSleepAndShutdown() {
  MemoryBoard board(240, 320);
  TinyOS os(board);
  std::vector<bool> screen;
  int sleeps = 0;
  bool shutDown = false;
  os.onScreen = [&screen](bool on) { screen.push_back(on); };
  os.setSleep([&sleeps](uint32_t) { ++sleeps; }, 60000, 250);
  os.onShutdown = [&shutDown]() { shutDown = true; };
  SettingsApp::install(os);
  os.begin();
  os.launch(SettingsApp::kName);
  step(os, 2);
  CHECK(os.isScreenOn());
  os.sleepNow();  // as Sleep in the menu: long before the idle time
  step(os, 2);
  CHECK(!os.isScreenOn() && !screen.empty() && !screen.back() && sleeps > 0);
  board.script().press(100, 150);  // a touch wakes it
  step(os);
  board.script().release();
  step(os, 2);
  CHECK(os.isScreenOn());
  os.shutdown();
  CHECK(shutDown);
}

/// Long strings (more than TinyJSON's 32 byte value buffer) in the JSON files.
static void testLongJsonStrings() {
  const std::string longPath = "/Music/A rather long album name, with commas/01 - The first song \"live\".mp3";
  Settings settings;
  settings.set("E-Book", "lastDocument", "/Books/Learning Android, 2nd Edition.mobi");  // no file: only in memory
  settings.set("Music", "lastDocument", longPath);
  Settings read;
  CHECK(read.parse(settings.toJson()));
  CHECK(read.get("E-Book", "lastDocument") == "/Books/Learning Android, 2nd Edition.mobi");
  CHECK(read.get("Music", "lastDocument") == longPath);
  // a calendar event with a long title and no time
  Agenda agenda;
  agenda.add(Date{2026, 12, 24}, "", "Christmas Eve dinner with the whole family at grandma's");
  agenda.add(Date{2026, 12, 25}, "10:00", "Short");
  Agenda agenda2;
  CHECK(agenda2.parse(agenda.toJson()) && agenda2.events().size() == 2);
  CHECK(agenda2.events().size() == 2 && agenda2.events()[0].title == "Christmas Eve dinner with the whole family at grandma's" &&
        agenda2.events()[0].time.empty() && agenda2.events()[1].title == "Short");
}

/// The sleep time of Settings: stored, it replaces the default of setSleep().
static void testSleepTime() {
  char tmpl[] = "/tmp/tinyos-sleep-XXXXXX";
  const char* dir = mkdtemp(tmpl);
  CHECK(dir != nullptr);
  if (dir == nullptr) return;
  PosixFileSystem fs(dir);
  CHECK(SleepTimeApp::text(0) == "Never" && SleepTimeApp::text(60000) == "After 1 minute" &&
        SleepTimeApp::text(30000) == "After 30 seconds" && SleepTimeApp::text(300000) == "After 5 minutes");
  {
    MemoryBoard board(240, 320);
    TinyOS os(board);
    os.setFileSystem(fs);
    SettingsApp::install(os);
    CHECK(!os.hasPowerSaving());
    os.setSleep([](uint32_t) {}, 60000, 250);
    os.begin();
    CHECK(os.hasPowerSaving() && os.sleepAfterMs() == 60000);  // the default
    os.launch(SettingsApp::kName);
    step(os, 2);
    SettingsApp* settings = dynamic_cast<SettingsApp*>(os.currentApp());
    CHECK(settings != nullptr && settings->sleepText() == "After 1 minute");
    os.launch(SleepTimeApp::kName);
    step(os, 2);
    SleepTimeApp* list = dynamic_cast<SleepTimeApp*>(os.currentApp());
    CHECK(list != nullptr && list->rowCount() > 4);
    if (list != nullptr) list->select(4);  // 300 s
    step(os, 3);
    CHECK(os.sleepAfterMs() == 300000 && os.currentAppName() == SettingsApp::kName);
    settings = dynamic_cast<SettingsApp*>(os.currentApp());
    CHECK(settings != nullptr && settings->sleepText() == "After 5 minutes");
  }
  {
    // a restart: the stored time, whether setSleep() comes before or after begin()
    MemoryBoard board(240, 320);
    TinyOS os(board);
    os.setFileSystem(fs);
    os.setSleep([](uint32_t) {}, 60000, 250);
    os.begin();
    CHECK(os.sleepAfterMs() == 300000);
    os.setSleep([](uint32_t) {}, 10000, 250);
    CHECK(os.sleepAfterMs() == 300000);
    // never: the screen stays on
    os.setSleepAfterMs(0);
    step(os, 2);
    CHECK(os.isScreenOn());
  }
}

int main() {
  testPath();
  testRegistry();
  testPosixFileSystem();
  testNavigation();
  testTouchRouting();
  testViewportDisplay();
  testStatusBarDate();
  testRuntimeFullScreen();
  testLauncher();
  testLauncherScroll();
  testMouse();
  testBuiltInApps();
  testEditorMenu();
  testSettings();
  testFileDelete();
  testTodo();
  testSettingsApp();
  testTimeZone();
  testCalendar();
  testAlarmClock();
  testPowerSaving();
  testSleepTime();
  testLongJsonStrings();
  testSleepAndShutdown();
  printf("%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
