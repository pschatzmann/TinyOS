#pragma once
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "TinyOS/Config.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

class Application;

/// Creates a new instance of an app (the OS deletes it when it is closed).
using AppFactory = std::function<Application*()>;

/**
 * @brief The registration of an app: its name, launcher icon and factory,
 * plus options that are set with the chainable setters:
 *
 *   os.registerApp("Notes", iconEditor, [] { return new NotesApp(); })
 *       .setColor(0x1E88E5)
 *       .setFileTypes(".txt,.md");
 */
struct AppInfo {
  std::string name;              ///< unique name, shown under the launcher icon
  IconPainter icon = nullptr;    ///< glyph drawn on the launcher tile
  RGB color;                     ///< color of the launcher tile
  bool hasColor = false;         ///< false: a color of the default palette is used
  AppFactory factory;            ///< creates the app
  std::string fileTypes;         ///< extensions the app opens, e.g. ".txt,.md"
  bool fullScreen = false;       ///< no status and navigation bar (edge swipes instead)
  bool hidden = false;           ///< not shown in the launcher (system apps)
  bool immersive = false;        ///< starts full screen, the app may show the bars (AppContext::setFullScreen())

  AppInfo& setColor(uint32_t hex) {
    color = rgb(hex);
    hasColor = true;
    return *this;
  }
  AppInfo& setColor(RGB c) {
    color = c;
    hasColor = true;
    return *this;
  }
  /// Comma separated extensions of the documents this app opens (e.g. ".txt,.md").
  AppInfo& setFileTypes(const char* extensions) {
    fileTypes = extensions != nullptr ? extensions : "";
    return *this;
  }
  AppInfo& addFileTypes(const char* extensions) {
    if (extensions == nullptr || *extensions == 0) return *this;
    if (!fileTypes.empty()) fileTypes += ",";
    fileTypes += extensions;
    return *this;
  }
  AppInfo& setFullScreen(bool full = true) {
    fullScreen = full;
    return *this;
  }
  /// The app starts full screen like with AppContext::setFullScreen(true): it
  /// can show the bars again (e.g. on a tap), and the left edge is its own.
  AppInfo& setImmersive(bool on = true) {
    immersive = on;
    return *this;
  }
  AppInfo& setHidden(bool hide = true) {
    hidden = hide;
    return *this;
  }
  AppInfo& setIcon(IconPainter painter) {
    icon = painter;
    return *this;
  }

  /// True if the app opens the document at path (see setFileTypes()).
  bool handles(const std::string& p) const { return !fileTypes.empty() && path::matchesExtension(p, fileTypes); }
};

/**
 * @brief All registered apps and the file type associations.
 *
 * The document type of a file is its extension. findForFile() first checks
 * the explicit associations (associate()), then the file types of the apps
 * in the order of registration.
 */
class AppRegistry {
 public:
  /// Registers an app. An app with the same name is replaced.
  AppInfo& add(const char* name, IconPainter icon, AppFactory factory) {
    AppInfo* info = findMutable(name);
    if (info == nullptr) {
      apps_.emplace_back();
      info = &apps_.back();
    } else {
      *info = AppInfo();
    }
    info->name = name;
    info->icon = icon;
    info->factory = std::move(factory);
    info->color = defaultColor(apps_.size() - 1);
    return *info;
  }

  /// Registers an app class with a default constructor.
  template <class T>
  AppInfo& add(const char* name, IconPainter icon) {
    return add(name, icon, []() -> Application* { return new T(); });
  }

  /// Removes an app. Returns false if there is none with this name.
  bool remove(const std::string& name) {
    for (auto it = apps_.begin(); it != apps_.end(); ++it) {
      if (it->name == name) {
        apps_.erase(it);
        return true;
      }
    }
    return false;
  }

  /// Opens files with the extensions (comma separated, e.g. ".jpg,.png") with the
  /// app. Takes precedence over the file types of the apps.
  void associate(const char* extensions, const char* appName) {
    associations_.emplace_back(extensions != nullptr ? extensions : "", appName != nullptr ? appName : "");
  }

  /// The app with the name, or nullptr.
  const AppInfo* find(const std::string& name) const {
    for (const AppInfo& info : apps_) {
      if (info.name == name) return &info;
    }
    return nullptr;
  }

  /// The app that opens the document at path, or nullptr.
  const AppInfo* findForFile(const std::string& p) const {
    for (auto it = associations_.rbegin(); it != associations_.rend(); ++it) {
      if (path::matchesExtension(p, it->first)) {
        const AppInfo* info = find(it->second);
        if (info != nullptr) return info;
      }
    }
    for (const AppInfo& info : apps_) {
      if (info.handles(p)) return &info;
    }
    return nullptr;
  }

  /// The apps shown in the launcher, in the order of registration.
  std::vector<const AppInfo*> launcherApps() const {
    std::vector<const AppInfo*> result;
    for (const AppInfo& info : apps_) {
      if (!info.hidden) result.push_back(&info);
    }
    return result;
  }

  size_t size() const { return apps_.size(); }
  const AppInfo& at(size_t index) const { return apps_[index]; }

 private:
  // deque: the AppInfo references stay valid when apps are added
  std::deque<AppInfo> apps_;
  std::vector<std::pair<std::string, std::string>> associations_;

  AppInfo* findMutable(const std::string& name) {
    for (AppInfo& info : apps_) {
      if (info.name == name) return &info;
    }
    return nullptr;
  }

  static RGB defaultColor(size_t index) {
    static const uint32_t palette[] = {0x1E88E5, 0x43A047, 0xE53935, 0x8E24AA, 0xFB8C00,
                                       0x00897B, 0x3949AB, 0xD81B60, 0x6D4C41, 0x546E7A};
    return rgb(palette[index % (sizeof(palette) / sizeof(palette[0]))]);
  }
};

}  // namespace tinyos
