// Game file access: the CD archives DRAGON1 / DRAGON2 and loose files on disk.
#pragma once
#include "bytes.h"
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace dl {

// DRAGON1 / DRAGON2 (TALES.EXE: index read 0x1f126, lookup 0x1f07b).
// u16 count, count x 25-byte entries {char name[16], u32 size, u32 offset, u8 0}.
class Archive {
public:
    explicit Archive(const std::string& path);
    ~Archive();
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;

    bool has(const std::string& name) const;
    Bytes read(const std::string& name) const;
    const std::string& path() const { return path_; }

    struct Entry { uint32_t offset, size; };
    const std::map<std::string, Entry>& entries() const { return entries_; }

private:
    std::string path_;
    FILE* f_ = nullptr;
    std::map<std::string, Entry> entries_;
};

// Looks a name up in the archives first (in the order added), then in each
// loose-file directory, as the game does. Names are case-insensitive and use
// '\' or '/' as the folder separator, e.g. "A4\\VACHE01.HNM".
class Resources {
public:
    void addArchive(const std::string& path);
    void addDirectory(const std::string& dir);

    std::optional<Bytes> tryLoad(const std::string& name) const;
    Bytes load(const std::string& name) const;  // throws if missing
    std::vector<std::string> list() const;      // archive names, sorted

    // A folder (or file) of that name in one of the loose-file directories, beside an archive or in one of
    // `more`; "" if there is none.
    std::string findBeside(const std::string& name, bool folder, const std::vector<std::string>& more = {}) const;

    static std::string normalize(const std::string& name);  // upper case, '\' separators

private:
    std::vector<std::unique_ptr<Archive>> archives_;
    std::vector<std::string> dirs_;
};

}  // namespace dl
