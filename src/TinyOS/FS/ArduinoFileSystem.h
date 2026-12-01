#pragma once
#include <utility>

#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

#if !defined(FILE_READ) || !defined(FILE_WRITE)
#error "Include the Arduino file system library (e.g. <SD.h> or <LittleFS.h>) before TinyOS/FS/ArduinoFileSystem.h"
#endif

/**
 * @brief FileSystem on an Arduino file system object with the usual API:
 * open(path, "r" / "w" or FILE_READ / FILE_WRITE), exists(), remove(), mkdir() and a File
 * type with read(), write(), seek(), position(), size(), isDirectory(),
 * openNextFile() and name(). Works e.g. with SD, SD_MMC, LittleFS and FFat
 * on the ESP32 and with the SD library of other cores:
 *
 *   SD.begin(SS);
 *   tinyos::ArduinoFileSystem<fs::SDFS> storage(SD);
 *   os.setFileSystem(storage);
 */
template <class FS>
class ArduinoFileSystem : public FileSystem {
 public:
  using FileT = decltype(std::declval<FS&>().open("/"));

  explicit ArduinoFileSystem(FS& fs) : fs_(fs) {}

  bool list(const std::string& dir, std::vector<FileInfo>& out) override {
    FileT folder = fs_.open(dir.c_str());
    if (!folder || !folder.isDirectory()) return false;
    for (FileT e = folder.openNextFile(); e; e = folder.openNextFile()) {
      FileInfo info;
      info.name = path::fileName(e.name());  // some cores return the full path
      info.isDirectory = e.isDirectory();
      info.size = info.isDirectory ? 0 : static_cast<uint32_t>(e.size());
      e.close();
      if (!info.name.empty()) out.push_back(info);
    }
    folder.close();
    return true;
  }

  std::unique_ptr<FileHandle> open(const std::string& p, bool write = false) override {
    if (write) {
      // FILE_WRITE appends with the SD library: start with an empty file
      if (fs_.exists(p.c_str())) fs_.remove(p.c_str());
      FileT f = openFile(fs_, p.c_str(), true, 0);
      if (!f) return nullptr;
      return std::unique_ptr<FileHandle>(new Handle(std::move(f)));
    }
    FileT f = openFile(fs_, p.c_str(), false, 0);
    if (!f || f.isDirectory()) return nullptr;
    return std::unique_ptr<FileHandle>(new Handle(std::move(f)));
  }

  bool exists(const std::string& p) override { return fs_.exists(p.c_str()); }

  bool isDirectory(const std::string& p) override {
    FileT f = fs_.open(p.c_str());
    const bool dir = f && f.isDirectory();
    if (f) f.close();
    return dir;
  }

  bool remove(const std::string& p) override { return fs_.remove(p.c_str()); }
  bool removeDirectory(const std::string& p) override { return fs_.rmdir(p.c_str()); }

  /// totalBytes() / usedBytes() of the file system (e.g. SD, LittleFS on the ESP32).
  bool usage(uint64_t& total, uint64_t& used) override { return usageOf(fs_, total, used, 0); }
  bool makeDirectory(const std::string& p) override { return fs_.mkdir(p.c_str()); }

 private:
  class Handle : public FileHandle {
   public:
    explicit Handle(FileT&& f) : f_(std::move(f)) {}
    ~Handle() override { close(); }
    size_t read(uint8_t* data, size_t len) override {
      const auto n = f_.read(data, len);
      return n > 0 ? static_cast<size_t>(n) : 0;
    }
    size_t write(const uint8_t* data, size_t len) override { return f_.write(data, len); }
    bool seek(uint32_t pos) override { return f_.seek(pos); }
    uint32_t position() override { return static_cast<uint32_t>(f_.position()); }
    uint32_t size() override { return static_cast<uint32_t>(f_.size()); }
    void close() override {
      if (open_) f_.close();
      open_ = false;
    }

   private:
    FileT f_;
    bool open_ = true;
  };

  FS& fs_;

  /// open() with the modes "r" / "w" (the FS of the ESP32, the SD_MMC of the
  /// Arduino-Emulator), else with FILE_READ / FILE_WRITE (e.g. SdFat).
  template <class F>
  static auto openFile(F& fs, const char* p, bool write, int) -> decltype(fs.open(p, "r")) {
    return fs.open(p, write ? "w" : "r");
  }
  template <class F>
  static FileT openFile(F& fs, const char* p, bool write, long) {
    return fs.open(p, write ? FILE_WRITE : FILE_READ);
  }

  template <class F>
  static auto usageOf(F& fs, uint64_t& total, uint64_t& used, int) -> decltype(fs.totalBytes(), fs.usedBytes(), bool()) {
    total = fs.totalBytes();
    used = fs.usedBytes();
    return total > 0;
  }
  template <class F>
  static bool usageOf(F&, uint64_t&, uint64_t&, long) {
    return false;
  }
};

}  // namespace tinyos
