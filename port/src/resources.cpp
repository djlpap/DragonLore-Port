#include "resources.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

namespace fs = std::filesystem;

namespace dl {

size_t readPaletteBlock(Span s, size_t p, Palette& pal) {
    for (;;) {
        uint8_t first = s.u8(p), count = s.u8(p + 1);
        p += 2;
        if (first == 0xFF && count == 0xFF) {
            if ((p & 1) && p < s.n && s.p[p] == 0xFF) p++;
            return p;
        }
        int n = count ? count : 256;
        s.need(p, size_t(n) * 3);
        for (int i = 0; i < n; i++) pal.put(first + i, s.p[p + 3 * i], s.p[p + 3 * i + 1], s.p[p + 3 * i + 2]);
        p += size_t(n) * 3;
    }
}

std::string Resources::normalize(const std::string& name) {
    std::string r = name;
    for (char& c : r) {
        if (c == '/') c = '\\';
        c = char(std::toupper(static_cast<unsigned char>(c)));
    }
    return r;
}

Archive::Archive(const std::string& path) : path_(path) {
    f_ = std::fopen(path.c_str(), "rb");
    if (!f_) throw std::runtime_error("cannot open archive " + path);
    Bytes head(0x10000);
    size_t got = std::fread(head.data(), 1, head.size(), f_);
    if (got < 2) throw FormatError("archive too small: " + path);
    unsigned count = rd16(head.data());
    for (unsigned k = 0; k < count; k++) {
        size_t o = 2 + 25 * size_t(k);
        if (o + 25 > got || head[o] == 0) break;  // unused slots are all zero and come last
        std::string name(reinterpret_cast<const char*>(&head[o]), strnlen(reinterpret_cast<const char*>(&head[o]), 16));
        entries_[Resources::normalize(name)] = Entry{rd32(&head[o + 20]), rd32(&head[o + 16])};
    }
}

Archive::~Archive() {
    if (f_) std::fclose(f_);
}

bool Archive::has(const std::string& name) const { return entries_.count(Resources::normalize(name)) != 0; }

Bytes Archive::read(const std::string& name) const {
    auto it = entries_.find(Resources::normalize(name));
    if (it == entries_.end()) throw std::runtime_error("not in archive: " + name);
    Bytes b(it->second.size);
    if (std::fseek(f_, long(it->second.offset), SEEK_SET) != 0 ||
        std::fread(b.data(), 1, b.size(), f_) != b.size())
        throw std::runtime_error("short read from " + path_ + ": " + name);
    return b;
}

void Resources::addArchive(const std::string& path) { archives_.push_back(std::make_unique<Archive>(path)); }
void Resources::addDirectory(const std::string& dir) { dirs_.push_back(dir); }

// Case-insensitive path lookup inside `dir` for a name like "A4\\VACHE01.HNM".
static std::optional<fs::path> findLoose(const fs::path& dir, const std::string& name) {
    fs::path cur = dir;
    size_t start = 0;
    while (start <= name.size()) {
        size_t end = name.find('\\', start);
        std::string part = name.substr(start, end == std::string::npos ? std::string::npos : end - start);
        std::error_code ec;
        bool found = false;
        for (auto& e : fs::directory_iterator(cur, ec)) {
            if (Resources::normalize(e.path().filename().string()) == part) {
                cur = e.path();
                found = true;
                break;
            }
        }
        if (!found) return std::nullopt;
        if (end == std::string::npos) return fs::is_regular_file(cur) ? std::optional<fs::path>(cur) : std::nullopt;
        start = end + 1;
    }
    return std::nullopt;
}

std::optional<Bytes> Resources::tryLoad(const std::string& rawName) const {
    std::string name = normalize(rawName);
    for (auto& a : archives_)
        if (a->has(name)) return a->read(name);
    for (auto& d : dirs_) {
        if (auto p = findLoose(d, name)) {
            std::ifstream in(*p, std::ios::binary);
            return Bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }
    }
    return std::nullopt;
}

Bytes Resources::load(const std::string& name) const {
    if (auto b = tryLoad(name)) return std::move(*b);
    throw std::runtime_error("file not found: " + name);
}

std::string Resources::findBeside(const std::string& name, bool folder, const std::vector<std::string>& more) const {
    std::vector<fs::path> where(dirs_.begin(), dirs_.end());
    for (auto& a : archives_) where.push_back(fs::path(a->path()).parent_path());
    where.insert(where.end(), more.begin(), more.end());
    for (auto& w : where) {
        std::error_code ec;
        if (folder ? fs::is_directory(w / name, ec) : fs::is_regular_file(w / name, ec)) return (w / name).string();
    }
    return "";
}

std::vector<std::string> Resources::list() const {
    std::set<std::string> names;
    for (auto& a : archives_)
        for (auto& kv : a->entries()) names.insert(kv.first);
    for (auto& d : dirs_) {
        std::error_code ec;
        for (auto& e : fs::recursive_directory_iterator(d, ec)) {
            if (!e.is_regular_file()) continue;
            std::string rel = fs::relative(e.path(), d).string();
            if (rel.find("_DAV") != std::string::npos || rel.rfind("UPSCALED", 0) == 0) continue;
            names.insert(normalize(rel));
        }
    }
    return {names.begin(), names.end()};
}

}  // namespace dl
