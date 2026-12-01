#pragma once
#include <string>

namespace tinyos {

/// Intent action: start the app normally.
constexpr const char* kActionMain = "main";
/// Intent action: show the document in Intent::path.
constexpr const char* kActionView = "view";
/// Intent action: create a new document in the folder Intent::path.
constexpr const char* kActionNew = "new";

/**
 * @brief Describes why an app is started: an action, an optional document
 * path and optional app defined data.
 *
 * Apps are destroyed when they leave the screen. Before that the OS calls
 * Application::saveState(), where the app can store what it needs to restore
 * itself (e.g. the folder of a file browser) in the intent. The OS keeps the
 * intent in the back stack and in the recent apps and passes it to begin()
 * when the app is started again.
 */
struct Intent {
  std::string action = kActionMain;
  std::string path;  ///< a document or folder
  std::string data;  ///< app defined state

  Intent() = default;
  Intent(const char* action, const std::string& path = "", const std::string& data = "")
      : action(action != nullptr ? action : kActionMain), path(path), data(data) {}

  /// Starts an app normally.
  static Intent main() { return Intent(kActionMain); }
  /// Opens the document at path.
  static Intent view(const std::string& path) { return Intent(kActionView, path); }
  /// Creates a new document in the folder dir.
  static Intent create(const std::string& dir) { return Intent(kActionNew, dir); }

  bool is(const char* a) const { return action == a; }
  bool isMain() const { return action == kActionMain; }
  bool isView() const { return action == kActionView; }
  bool isNew() const { return action == kActionNew; }
};

}  // namespace tinyos
