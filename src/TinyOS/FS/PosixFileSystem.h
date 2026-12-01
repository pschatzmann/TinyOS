#pragma once
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#if __has_include(<sys/statvfs.h>) && !defined(ESP32)
#include <sys/statvfs.h>
#define TINYOS_HAS_STATVFS 1
#endif

#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief FileSystem on the POSIX API (stdio, dirent, stat): the desktop, and
 * on the ESP32 every file system mounted in the VFS (e.g. SD at "/sd",
 * LittleFS at "/littlefs").
 *
 * All paths are relative to a root folder: with root "/home/me/docs" the
 * TinyOS path "/notes.txt" is the file "/home/me/docs/notes.txt".
 */
class PosixFileSystem : public FileSystem {
 public:
  explicit PosixFileSystem(const std::string& root = "") : root_(root) {
    while (root_.size() > 1 && root_.back() == '/') root_.pop_back();
  }

  bool list(const std::string& dir, std::vector<FileInfo>& out) override {
    const std::string native = toNative(dir);
    DIR* d = opendir(native.c_str());
    if (d == nullptr) return false;
    while (struct dirent* e = readdir(d)) {
      const std::string name = e->d_name;
      if (name == "." || name == "..") continue;
      FileInfo info;
      info.name = name;
      struct stat st;
      if (stat(path::join(native, name).c_str(), &st) == 0) {
        info.isDirectory = S_ISDIR(st.st_mode);
        info.size = info.isDirectory ? 0 : static_cast<uint32_t>(st.st_size);
      }
      out.push_back(info);
    }
    closedir(d);
    return true;
  }

  std::unique_ptr<FileHandle> open(const std::string& p, bool write = false) override {
    if (!write && isDirectory(p)) return nullptr;
    FILE* f = fopen(toNative(p).c_str(), write ? "wb" : "rb");
    if (f == nullptr) return nullptr;
    return std::unique_ptr<FileHandle>(new Handle(f));
  }

  bool exists(const std::string& p) override {
    struct stat st;
    return stat(toNative(p).c_str(), &st) == 0;
  }

  bool isDirectory(const std::string& p) override {
    struct stat st;
    return stat(toNative(p).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
  }

  bool remove(const std::string& p) override { return ::remove(toNative(p).c_str()) == 0; }
  bool removeDirectory(const std::string& p) override { return ::rmdir(toNative(p).c_str()) == 0; }

  bool usage(uint64_t& total, uint64_t& used) override {
#if defined(TINYOS_HAS_STATVFS)
    struct statvfs st;
    if (statvfs(toNative("/").c_str(), &st) != 0) return false;
    total = static_cast<uint64_t>(st.f_blocks) * st.f_frsize;
    used = total - static_cast<uint64_t>(st.f_bavail) * st.f_frsize;
    return true;
#else
    (void)total;
    (void)used;
    return false;
#endif
  }

  bool makeDirectory(const std::string& p) override {
#if defined(_WIN32)
    return ::mkdir(toNative(p).c_str()) == 0;
#else
    return ::mkdir(toNative(p).c_str(), 0777) == 0;
#endif
  }

  /// The native path of a TinyOS path.
  std::string toNative(const std::string& p) const {
    if (root_.empty()) return p.empty() ? "/" : p;
    if (p.empty() || p == "/") return root_;
    return path::join(root_, p);
  }

  const std::string& root() const { return root_; }

 private:
  class Handle : public FileHandle {
   public:
    explicit Handle(FILE* f) : f_(f) {}
    ~Handle() override { close(); }
    size_t read(uint8_t* data, size_t len) override { return f_ ? fread(data, 1, len, f_) : 0; }
    size_t write(const uint8_t* data, size_t len) override { return f_ ? fwrite(data, 1, len, f_) : 0; }
    bool seek(uint32_t pos) override { return f_ && fseek(f_, static_cast<long>(pos), SEEK_SET) == 0; }
    uint32_t position() override { return f_ ? static_cast<uint32_t>(ftell(f_)) : 0; }
    uint32_t size() override {
      if (!f_) return 0;
      const long pos = ftell(f_);
      fseek(f_, 0, SEEK_END);
      const long end = ftell(f_);
      fseek(f_, pos, SEEK_SET);
      return end < 0 ? 0 : static_cast<uint32_t>(end);
    }
    void close() override {
      if (f_) fclose(f_);
      f_ = nullptr;
    }

   private:
    FILE* f_;
  };

  std::string root_;
};

}  // namespace tinyos
