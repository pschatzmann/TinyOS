#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace tinyos {

/// Helpers for '/' separated paths ("/books/novel.mobi").
namespace path {

inline char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

inline std::string toLower(std::string s) {
  for (char& c : s) c = lower(c);
  return s;
}

/// The name after the last '/' ("/a/b.txt" -> "b.txt").
inline std::string fileName(const std::string& p) {
  const size_t slash = p.find_last_of('/');
  return slash == std::string::npos ? p : p.substr(slash + 1);
}

/// The extension in lower case including the dot ("/a/B.TXT" -> ".txt"), or "".
inline std::string extension(const std::string& p) {
  const std::string name = fileName(p);
  const size_t dot = name.find_last_of('.');
  if (dot == std::string::npos || dot == 0) return "";
  return toLower(name.substr(dot));
}

/// The folder of p ("/a/b.txt" -> "/a", "/a" -> "/", "/" -> "/").
inline std::string parent(const std::string& p) {
  if (p.empty() || p == "/") return "/";
  std::string s = p;
  while (s.size() > 1 && s.back() == '/') s.pop_back();
  const size_t slash = s.find_last_of('/');
  if (slash == std::string::npos) return "/";
  if (slash == 0) return "/";
  return s.substr(0, slash);
}

/// dir + "/" + name without doubled separators.
inline std::string join(const std::string& dir, const std::string& name) {
  if (dir.empty()) return name;
  if (name.empty()) return dir;
  if (dir.back() == '/') return dir + (name.front() == '/' ? name.substr(1) : name);
  return dir + (name.front() == '/' ? name : "/" + name);
}

/// True if the extension of p is in the comma separated list (e.g. ".txt,.md").
/// The comparison ignores case; entries without a leading dot are accepted.
inline bool matchesExtension(const std::string& p, const std::string& list) {
  const std::string ext = extension(p);
  if (ext.empty()) return false;
  size_t start = 0;
  while (start <= list.size()) {
    size_t comma = list.find(',', start);
    if (comma == std::string::npos) comma = list.size();
    std::string item = list.substr(start, comma - start);
    item.erase(std::remove(item.begin(), item.end(), ' '), item.end());
    if (!item.empty()) {
      if (item[0] != '.') item = "." + item;
      if (toLower(item) == ext) return true;
    }
    start = comma + 1;
  }
  return false;
}

/// Human readable size ("512 B", "12.5 KB", "3.1 MB").
inline std::string formatSize(uint32_t bytes) {
  char buf[24];
  if (bytes < 1024) {
    snprintf(buf, sizeof(buf), "%u B", static_cast<unsigned>(bytes));
  } else if (bytes < 1024u * 1024u) {
    snprintf(buf, sizeof(buf), "%.1f KB", bytes / 1024.0);
  } else {
    snprintf(buf, sizeof(buf), "%.1f MB", bytes / (1024.0 * 1024.0));
  }
  return buf;
}

}  // namespace path

/// One entry of a folder.
struct FileInfo {
  std::string name;  ///< without the folder
  bool isDirectory = false;
  uint32_t size = 0;
};

/**
 * @brief An open file. Has the Arduino style methods that TinyMobi and
 * TinyJPEG expect from a file (read, seek, position, size, available).
 */
class FileHandle {
 public:
  virtual ~FileHandle() = default;
  virtual size_t read(uint8_t* data, size_t len) = 0;
  virtual size_t write(const uint8_t* data, size_t len) = 0;
  virtual bool seek(uint32_t pos) = 0;
  virtual uint32_t position() = 0;
  virtual uint32_t size() = 0;
  virtual void close() {}
  int available() {
    const uint32_t s = size(), p = position();
    return p < s ? static_cast<int>(s - p) : 0;
  }
};

/**
 * @brief The storage of TinyOS: an abstract file system with '/' separated
 * paths. Implementations: PosixFileSystem (desktop, ESP32 VFS) and
 * ArduinoFileSystem (any Arduino FS like SD, LittleFS, SD_MMC).
 */
class FileSystem {
 public:
  virtual ~FileSystem() = default;

  /// Adds the entries of the folder dir to out. False if dir is not a folder.
  virtual bool list(const std::string& dir, std::vector<FileInfo>& out) = 0;
  /// Opens a file for reading, or for writing (truncated). nullptr on error.
  virtual std::unique_ptr<FileHandle> open(const std::string& path, bool write = false) = 0;
  virtual bool exists(const std::string& path) = 0;
  virtual bool isDirectory(const std::string& path) = 0;
  /// Removes a file.
  virtual bool remove(const std::string& path) = 0;
  /// Removes an empty folder.
  virtual bool removeDirectory(const std::string& path) { return remove(path); }
  virtual bool makeDirectory(const std::string& path) = 0;

  /// Size and used space of the storage in bytes. False if unknown.
  virtual bool usage(uint64_t& total, uint64_t& used) {
    (void)total;
    (void)used;
    return false;
  }

  /// Removes a file, or a folder with all its content. False if something
  /// could not be removed.
  bool removeAll(const std::string& p) {
    if (p.empty() || p == "/") return false;  // never the whole storage
    if (!isDirectory(p)) return remove(p);
    std::vector<FileInfo> entries;
    list(p, entries);
    bool ok = true;
    for (const FileInfo& e : entries) ok = removeAll(path::join(p, e.name)) && ok;
    return removeDirectory(p) && ok;
  }

  /// The entries of a folder: folders first, then files, each sorted by name.
  /// Hidden entries (names starting with '.') are left out unless showHidden.
  std::vector<FileInfo> listSorted(const std::string& dir, bool showHidden = false) {
    std::vector<FileInfo> entries;
    list(dir, entries);
    if (!showHidden) {
      entries.erase(std::remove_if(entries.begin(), entries.end(),
                                   [](const FileInfo& e) { return e.name.empty() || e.name[0] == '.'; }),
                    entries.end());
    }
    std::sort(entries.begin(), entries.end(), [](const FileInfo& a, const FileInfo& b) {
      if (a.isDirectory != b.isDirectory) return a.isDirectory;
      return path::toLower(a.name) < path::toLower(b.name);
    });
    return entries;
  }

  /// Reads at most maxBytes of a file into out. truncated (optional) is set when
  /// the file is larger. False if the file cannot be read.
  bool readText(const std::string& p, std::string& out, size_t maxBytes = SIZE_MAX, bool* truncated = nullptr) {
    std::unique_ptr<FileHandle> f = open(p);
    if (!f) return false;
    const uint32_t total = f->size();
    const size_t n = total < maxBytes ? total : maxBytes;
    out.assign(n, '\0');
    size_t got = 0;
    while (got < n) {
      const size_t r = f->read(reinterpret_cast<uint8_t*>(&out[got]), n - got);
      if (r == 0) break;
      got += r;
    }
    out.resize(got);
    if (truncated != nullptr) *truncated = total > got;
    return true;
  }

  /// Reads a binary file (at most maxBytes). False if it cannot be read or is larger.
  bool readBytes(const std::string& p, std::vector<uint8_t>& out, size_t maxBytes = SIZE_MAX) {
    std::unique_ptr<FileHandle> f = open(p);
    if (!f) return false;
    const uint32_t total = f->size();
    if (total > maxBytes) return false;
    out.resize(total);
    size_t got = 0;
    while (got < total) {
      const size_t r = f->read(out.data() + got, total - got);
      if (r == 0) break;
      got += r;
    }
    out.resize(got);
    return got == total;
  }

  /// Replaces the content of a file.
  bool writeText(const std::string& p, const std::string& text) {
    std::unique_ptr<FileHandle> f = open(p, true);
    if (!f) return false;
    const size_t n = f->write(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    f->close();
    return n == text.size();
  }
};

}  // namespace tinyos
