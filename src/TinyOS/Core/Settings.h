#pragma once
/**
 * @file Settings.h
 * @brief The settings of the system and the apps, stored as a JSON file with
 * TinyJSON (https://github.com/pschatzmann/TinyJSON):
 *
 *   {
 *     "darkMode": false,
 *     "values": [
 *       {"app": "E-Book", "key": "lastDocument", "value": "/Books/novel.mobi"},
 *       {"app": "Images", "key": "lastDocument", "value": "/Pictures/gradient.bmp"}
 *     ]
 *   }
 */
#include <string>
#include <vector>

// TinyJSON names stay in their namespace (Reader, Status, Error, ... would
// collide with the names of other libraries)
#ifndef NO_TINYJSON_NAMESPACE
#define NO_TINYJSON_NAMESPACE
#endif
#include "TinyOS/Core/JsonText.h"
#include "TinyJSON.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief Settings as text values per app and key, plus the dark mode of the
 * system, kept in a JSON file of the storage. set() saves at once.
 */
class Settings {
 public:
  /// The key of the last opened document of an app.
  static constexpr const char* kLastDocument = "lastDocument";
  /// Largest settings file that is read.
  static constexpr size_t kMaxBytes = 16 * 1024;

  /// Uses the file at path of the storage and loads it (if it exists).
  bool begin(FileSystem* fs, const std::string& path = "/.tinyos/settings.json") {
    fs_ = fs;
    path_ = path;
    return load();
  }

  /// Reads the file. False if there is none or it is not valid JSON (the
  /// settings are empty then).
  bool load() {
    values_.clear();
    hasDarkMode_ = false;
    std::string json;
    if (fs_ == nullptr || !fs_->readText(path_, json, kMaxBytes)) return false;
    return parse(json);
  }

  /// Reads the settings from JSON text.
  bool parse(const std::string& json) {
    values_.clear();
    hasDarkMode_ = false;
    Entry current;
    auto onDark = [this](const TinyJSON::Value& v) {
      bool dark = false;
      if (v.as(dark)) {
        darkMode_ = dark;
        hasDarkMode_ = true;
      }
      return true;
    };
    // the fields of an entry are written in this order: app, key, value
    // the strings in chunks: a value may be longer than TinyJSON's value buffer (e.g. a path)
    auto onApp = jsonText([&current](const std::string& s) {
      current = Entry();
      current.app = s;
      return true;
    });
    auto onKey = jsonText([&current](const std::string& s) {
      current.key = s;
      return true;
    });
    auto onValue = jsonText([this, &current](const std::string& s) {
      current.value = s;
      if (!current.app.empty() && !current.key.empty()) put(current.app, current.key, current.value);
      return true;
    });
    TinyJSON::Reader reader;
    reader.on("darkMode", onDark);
    reader.onString("values[].app", onApp);
    reader.onString("values[].key", onKey);
    reader.onString("values[].value", onValue);
    const TinyJSON::Status status = reader.parse(json.data(), json.size());
    return status.error == TinyJSON::Error::None;
  }

  /// Writes the file. False if there is no storage or it cannot be written.
  bool save() {
    if (fs_ == nullptr) return false;
    const std::string folder = path::parent(path_);
    if (folder != "/" && !fs_->isDirectory(folder)) fs_->makeDirectory(folder);
    return fs_->writeText(path_, toJson());
  }

  /// The settings as JSON text.
  std::string toJson() const {
    StringSink sink;
    TinyJSON::Writer writer(sink);
    writer.beginObject();
    if (hasDarkMode_) writer.write("darkMode", darkMode_);
    writer.beginArray("values");
    for (const Entry& e : values_) {
      writer.beginObject();
      writer.write("app", e.app.c_str());
      writer.write("key", e.key.c_str());
      writer.write("value", e.value.c_str());
      writer.endObject();
    }
    writer.endArray();
    writer.endObject();
    return sink.text;
  }

  /// The value of the key of the app, or defaultValue.
  std::string get(const std::string& app, const std::string& key, const std::string& defaultValue = "") const {
    for (const Entry& e : values_) {
      if (e.app == app && e.key == key) return e.value;
    }
    return defaultValue;
  }

  /// Sets the value of the key of the app and saves (if it changed).
  void set(const std::string& app, const std::string& key, const std::string& value) {
    if (has(app, key) && get(app, key) == value) return;
    put(app, key, value);
    save();
  }

  bool has(const std::string& app, const std::string& key) const {
    for (const Entry& e : values_) {
      if (e.app == app && e.key == key) return true;
    }
    return false;
  }

  /// True if the dark mode was stored.
  bool hasDarkMode() const { return hasDarkMode_; }
  bool darkMode() const { return darkMode_; }
  void setDarkMode(bool dark) {
    if (hasDarkMode_ && darkMode_ == dark) return;
    darkMode_ = dark;
    hasDarkMode_ = true;
    save();
  }

  /// The path of the settings file.
  const std::string& path() const { return path_; }
  size_t size() const { return values_.size(); }

 private:
  struct Entry {
    std::string app, key, value;
  };

  /// Collects the JSON text of the writer.
  struct StringSink : public TinyJSON::Sink {
    std::string text;
    TinyJSON::Error write(const char* data, size_t length) override {
      text.append(data, length);
      return TinyJSON::Error::None;
    }
  };

  FileSystem* fs_ = nullptr;
  std::string path_ = "/.tinyos/settings.json";
  std::vector<Entry> values_;
  bool darkMode_ = false;
  bool hasDarkMode_ = false;

  void put(const std::string& app, const std::string& key, const std::string& value) {
    for (Entry& e : values_) {
      if (e.app == app && e.key == key) {
        e.value = value;
        return;
      }
    }
    values_.push_back(Entry{app, key, value});
  }

  /// A string value (escapes decoded); "" for other types.
};

}  // namespace tinyos
