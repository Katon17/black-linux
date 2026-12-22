#include "gpu/texturedumper.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "gpu/shaders.h"

namespace gpu::texturedumper {

namespace {

namespace fs = std::filesystem;

constexpr size_t kKeyDigits = 16;
constexpr uint32_t kMaxSide = 16384;  // D3D's 2D texture limit
constexpr uint32_t kDumpDds = 1;      // texture_dump_format
constexpr size_t kPaletteBytes = 256 * 4;
constexpr auto kSettle = std::chrono::milliseconds(500);  // files still being copied in
constexpr auto kPoll = std::chrono::seconds(1);          // folder scans are throttled

using Clock = std::chrono::steady_clock;

// ------------------------------------------------------------------ DDS header offsets
constexpr uint32_t FourCC(const char* s) {
    return uint32_t(uint8_t(s[0])) | uint32_t(uint8_t(s[1])) << 8 | uint32_t(uint8_t(s[2])) << 16 |
           uint32_t(uint8_t(s[3])) << 24;
}

constexpr uint32_t kDdsMagic = FourCC("DDS ");
constexpr size_t kDdsSize = 4;
constexpr size_t kDdsFlags = 8;
constexpr size_t kDdsHeight = 12;
constexpr size_t kDdsWidth = 16;
constexpr size_t kDdsPitch = 20;
constexpr size_t kDdsMipCount = 28;
constexpr size_t kDdsPixelSize = 76;
constexpr size_t kDdsPixelFlags = 80;
constexpr size_t kDdsFourCC = 84;
constexpr size_t kDdsBitCount = 88;
constexpr size_t kDdsRedMask = 92;
constexpr size_t kDdsGreenMask = 96;
constexpr size_t kDdsBlueMask = 100;
constexpr size_t kDdsAlphaMask = 104;
constexpr size_t kDdsCaps = 108;
constexpr size_t kDdsHeaderBytes = 128;
constexpr size_t kDx10Format = 128;
constexpr size_t kDx10HeaderBytes = 148;

constexpr uint32_t kDdsHeaderSize = 124;
constexpr uint32_t kDdsPixelFormatSize = 32;
constexpr uint32_t kDdsdRequired = 0x1007;  // caps, height, width, pixel format
constexpr uint32_t kDdsdPitch = 0x8;
constexpr uint32_t kDdsdMipCount = 0x20000;
constexpr uint32_t kDdsdLinearSize = 0x80000;
constexpr uint32_t kDdpfAlphaPixels = 0x1;
constexpr uint32_t kDdpfFourCC = 0x4;
constexpr uint32_t kDdpfRgb = 0x40;
constexpr uint32_t kCapsComplex = 0x8;
constexpr uint32_t kCapsTexture = 0x1000;
constexpr uint32_t kCapsMipmap = 0x400000;
constexpr uint32_t kRedOfBgra = 0x00FF0000;
constexpr uint32_t kGreenMask = 0x0000FF00;
constexpr uint32_t kBlueOfBgra = 0x000000FF;
constexpr uint32_t kRedOfRgba = 0x000000FF;
constexpr uint32_t kAlphaMask = 0xFF000000;

uint32_t Read32(const std::vector<uint8_t>& b, size_t at) {
    uint32_t v;
    std::memcpy(&v, &b[at], 4);
    return v;
}

void Write32(std::vector<uint8_t>& b, size_t at, uint32_t v) { std::memcpy(&b[at], &v, 4); }

bool Ieq(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (std::tolower(uint8_t(a[i])) != std::tolower(uint8_t(b[i]))) return false;
    return true;
}

// ------------------------------------------------------------------ the latched settings and the pack state

struct Latched {
    bool replacing = false;
    bool dumping = false;
    uint32_t format = 0;
    bool operator==(const Latched&) const = default;
};

struct Pack {
    Latched set;
    std::atomic<uint32_t> generation{1};
    std::atomic<bool> active{false};   // replacement is on and the pack list is not empty
    std::atomic<bool> dumping{false};
    std::atomic<uint32_t> dump_format{0};
    fs::path pack_dir;
    fs::path dump_dir;
    std::unordered_map<uint64_t, fs::path> files;  // by the key in their names; written by the worker alone
    std::once_flag worker_once;
    std::mutex lock;  // everything below
    uint32_t revision = 0;  // a load started before the pack was listed again is dropped
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    std::unordered_set<uint64_t> asked;
    std::unordered_map<uint64_t, std::optional<Image>> loaded;  // empty: the file did not load
    std::unordered_set<uint64_t> dumped;
    // folder polling: a seen but not yet settled listing
    std::unordered_map<uint64_t, fs::path> pending;
    bool pending_set = false;
    bool listed = false;
    bool reload_pending = false;
    bool scan_now = false;
    Clock::time_point pending_since;
    bool stop = false;
    std::thread worker;

    ~Pack() {
        {
            std::lock_guard l(lock);
            stop = true;
        }
        wake.notify_all();
        if (worker.joinable()) worker.join();
    }
};

Pack g;

void ScanPack();

// Worker

void StartWorker() {
    std::call_once(g.worker_once, [] {
        g.worker = std::thread([] {
            for (;;) {
                std::function<void()> job;
                bool scan = false;
                {
                    std::unique_lock l(g.lock);
                    g.wake.wait_for(l, kPoll, [] { return !g.jobs.empty() || g.stop || g.scan_now; });
                    if (g.stop) return;
                    if (!g.jobs.empty()) {
                        job = std::move(g.jobs.front());
                        g.jobs.pop_front();
                    } else {
                        g.scan_now = false;
                        scan = true;
                    }
                }
                if (job) {
                    job();
                } else if (scan) {
                    ScanPack();
                }
            }
        });
    });
}

void Post(std::function<void()> job) {
    StartWorker();
    {
        std::lock_guard l(g.lock);
        g.jobs.push_back(std::move(job));
    }
    g.wake.notify_one();
}

// ------------------------------------------------------------------ pack format helpers

bool Uncompressed(PackFormat f) { return f == PackFormat::BGRA8 || f == PackFormat::RGBA8; }

PackFormat PackFormatFromHost(Host h) {
    switch (h) {
        case Host::BC1: return PackFormat::BC1;
        case Host::BC2: return PackFormat::BC2;
        case Host::BC3: return PackFormat::BC3;
        case Host::BGRA8: return PackFormat::BGRA8;
        default: return PackFormat::BGRA8;
    }
}

Host HostFromPackFormat(PackFormat f) {
    switch (f) {
        case PackFormat::BC1: return Host::BC1;
        case PackFormat::BC2: return Host::BC2;
        case PackFormat::BC3: return Host::BC3;
        case PackFormat::BC7: return Host::BC1;  // no Host for BC7; only the block readers use it
        case PackFormat::BGRA8:
        case PackFormat::RGBA8: return Host::BGRA8;
        default: return Host::BGRA8;
    }
}

struct LevelShape {
    uint32_t pitch;
    uint32_t rows;
};

// pitch 0: a format packs cannot use
LevelShape Shape(PackFormat f, uint32_t w, uint32_t h) {
    uint32_t blocks_x = std::max(1u, (w + 3) / 4);
    uint32_t blocks_y = std::max(1u, (h + 3) / 4);
    switch (f) {
        case PackFormat::BC1: return {blocks_x * 8, blocks_y};
        case PackFormat::BC2:
        case PackFormat::BC3:
        case PackFormat::BC7: return {blocks_x * 16, blocks_y};
        case PackFormat::BGRA8:
        case PackFormat::RGBA8: return {w * 4, h};
        default: return {0, 0};
    }
}

uint32_t FullChain(uint32_t w, uint32_t h) {
    uint32_t n = 1;
    while ((std::max(w, h) >> n) > 0) n++;
    return n;
}

// ------------------------------------------------------------------ names

// the 16 hex digit part of a name such as 256x256_0123456789abcdef_DXT1, 0 without one
uint64_t KeyInName(const fs::path& stem) {
    std::string s = stem.string();
    size_t start = 0;
    while (start < s.size()) {
        size_t end = s.find('_', start);
        if (end == std::string::npos) end = s.size();
        std::string part = s.substr(start, end - start);
        if (part.size() == kKeyDigits) {
            bool hex = true;
            for (char c : part)
                if (!std::isxdigit(uint8_t(c))) {
                    hex = false;
                    break;
                }
            if (hex) return std::stoull(part, nullptr, 16);
        }
        if (end == s.size()) break;
        start = end + 1;
    }
    return 0;
}

std::string DumpName(uint64_t key, const TextureDesc& d, const char* extension) {
    char name[96];
    std::snprintf(name, sizeof(name), "%ux%u_%016llx_%s.%s", d.width, d.height,
                  static_cast<unsigned long long>(key), Format(d.format).name, extension);
    return name;
}

std::unordered_map<uint64_t, fs::path> ListPack(const fs::path& dir) {
    std::unordered_map<uint64_t, fs::path> files;
    std::error_code ec;
    fs::recursive_directory_iterator it(dir, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::path& p = it->path();
        std::string ext = p.extension().string();
        bool image = Ieq(ext, ".dds") || Ieq(ext, ".png");
        uint64_t key = image ? KeyInName(p.stem()) : 0;
        if (key) files.emplace(key, p);
    }
    return files;
}

// the pack folders: textures/replacement and, while dumping, textures/dumps
std::unordered_map<uint64_t, fs::path> ListAll(const fs::path& pack_dir, const fs::path& dump_dir) {
    std::unordered_map<uint64_t, fs::path> files;
    for (const fs::path& dir : {pack_dir, dump_dir}) {
        if (dir.empty()) continue;
        auto listed = ListPack(dir);
        for (auto& [key, path] : listed) files.emplace(key, path);
    }
    return files;
}

// ------------------------------------------------------------------ DDS files

// "DDS " then DDS_HEADER, byte offsets from the file start; the DX10 fields follow when the FourCC is DX10
bool DdsFormat(const std::vector<uint8_t>& f, PackFormat& out, size_t& data) {
    data = kDdsHeaderBytes;
    uint32_t flags = Read32(f, kDdsPixelFlags);
    uint32_t cc = Read32(f, kDdsFourCC);
    if (flags & kDdpfFourCC) {
        if (cc == FourCC("DXT1")) {
            out = PackFormat::BC1;
            return true;
        }
        if (cc == FourCC("DXT3")) {
            out = PackFormat::BC2;
            return true;
        }
        if (cc == FourCC("DXT5")) {
            out = PackFormat::BC3;
            return true;
        }
        if (cc != FourCC("DX10") || f.size() < kDx10HeaderBytes) return false;
        data = kDx10HeaderBytes;
        switch (Read32(f, kDx10Format)) {
            case 1: out = PackFormat::BC1; return true;
            case 2: out = PackFormat::BC2; return true;
            case 3: out = PackFormat::BC3; return true;
            case 7: out = PackFormat::BC7; return true;
            default: return false;
        }
    }
    if (!(flags & kDdpfRgb) || Read32(f, kDdsBitCount) != 32) return false;
    if (Read32(f, kDdsRedMask) == kRedOfBgra) {
        out = PackFormat::BGRA8;
        return true;
    }
    if (Read32(f, kDdsRedMask) == kRedOfRgba) {
        out = PackFormat::RGBA8;
        return true;
    }
    return false;
}

// X8R8G8B8 and the like: alpha bytes left undefined
void MakeOpaque(Image& img) {
    for (Level& l : img.levels) {
        for (size_t i = 3; i < l.px.size(); i += 4) l.px[i] = 0xFF;
    }
}

bool ReadDds(const fs::path& path, Image& img) {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> f{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (f.size() < kDdsHeaderBytes || Read32(f, 0) != kDdsMagic) return false;
    size_t at = 0;
    PackFormat fmt = PackFormat::BGRA8;
    if (!DdsFormat(f, fmt, at)) return false;
    img.format = fmt;
    img.width = Read32(f, kDdsWidth);
    img.height = Read32(f, kDdsHeight);
    if (!img.width || !img.height) return false;
    if (img.width > kMaxSide || img.height > kMaxSide) return false;
    uint32_t mips = (Read32(f, kDdsFlags) & kDdsdMipCount) ? Read32(f, kDdsMipCount) : 1;
    uint32_t levels = std::clamp(mips, 1u, FullChain(img.width, img.height));
    for (uint32_t l = 0; l < levels; l++) {
        LevelShape s = Shape(fmt, std::max(img.width >> l, 1u), std::max(img.height >> l, 1u));
        size_t bytes = size_t(s.pitch) * s.rows;
        if (at + bytes > f.size()) break;  // short file: the levels it holds
        img.levels.push_back({std::vector<uint8_t>(f.begin() + at, f.begin() + at + bytes), s.pitch});
        at += bytes;
    }
    uint32_t flags = Read32(f, kDdsPixelFlags);
    if (!(flags & kDdpfFourCC) && !(flags & kDdpfAlphaPixels)) MakeOpaque(img);
    return !img.levels.empty();
}

std::vector<uint8_t> DdsHeader(const Image& img) {
    std::vector<uint8_t> h(kDdsHeaderBytes);
    bool bc = !Uncompressed(img.format);
    uint32_t levels = uint32_t(img.levels.size());
    const Level& top = img.levels[0];
    Write32(h, 0, kDdsMagic);
    Write32(h, kDdsSize, kDdsHeaderSize);
    Write32(h, kDdsFlags, kDdsdRequired | kDdsdMipCount | (bc ? kDdsdLinearSize : kDdsdPitch));
    Write32(h, kDdsHeight, img.height);
    Write32(h, kDdsWidth, img.width);
    Write32(h, kDdsPitch, bc ? uint32_t(top.px.size()) : top.pitch);
    Write32(h, kDdsMipCount, levels);
    Write32(h, kDdsPixelSize, kDdsPixelFormatSize);
    Write32(h, kDdsCaps, kCapsTexture | (levels > 1 ? kCapsComplex | kCapsMipmap : 0));
    if (bc) {
        const char* cc = "DXT1";
        if (img.format == PackFormat::BC2) cc = "DXT3";
        if (img.format == PackFormat::BC3) cc = "DXT5";
        Write32(h, kDdsPixelFlags, kDdpfFourCC);
        Write32(h, kDdsFourCC, FourCC(cc));
        return h;
    }
    Write32(h, kDdsPixelFlags, kDdpfRgb | kDdpfAlphaPixels);
    Write32(h, kDdsBitCount, 32);
    Write32(h, kDdsRedMask, kRedOfBgra);
    Write32(h, kDdsGreenMask, kGreenMask);
    Write32(h, kDdsBlueMask, kBlueOfBgra);
    Write32(h, kDdsAlphaMask, kAlphaMask);
    return h;
}

void WriteDds(const fs::path& path, const Image& img) {
    std::error_code ec;
    if (fs::exists(path, ec)) return;
    std::ofstream out(path, std::ios::binary);
    std::vector<uint8_t> header = DdsHeader(img);
    out.write(reinterpret_cast<const char*>(header.data()), std::streamsize(header.size()));
    for (const Level& l : img.levels) {
        out.write(reinterpret_cast<const char*>(l.px.data()), std::streamsize(l.px.size()));
    }
    if (!out) LOGE("texture dump: %s not written", path.string().c_str());
}

// ------------------------------------------------------------------ PNG files

bool ReadPng(const fs::path& path, Image& img) {
    SDL_Surface* s = SDL_LoadPNG(path.string().c_str());
    if (!s) return false;
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(s);
    if (!c) return false;
    uint32_t w = c->w, h = c->h;
    if (!w || !h || w > kMaxSide || h > kMaxSide) {
        SDL_DestroySurface(c);
        return false;
    }
    Level top{std::vector<uint8_t>(size_t(w) * h * 4), w * 4};
    // the ARGB8888 surface's memory is B,G,R,A per texel
    for (uint32_t y = 0; y < h; y++)
        std::memcpy(&top.px[size_t(y) * top.pitch], (const uint8_t*)c->pixels + size_t(y) * c->pitch,
                     size_t(w) * 4);
    img.format = PackFormat::BGRA8;
    img.width = w;
    img.height = h;
    img.levels.push_back(std::move(top));
    SDL_DestroySurface(c);
    return true;
}

void WritePng(const fs::path& path, const Image& img) {
    std::error_code ec;
    if (fs::exists(path, ec)) return;
    const Level& top = img.levels[0];
    std::vector<uint8_t> px;
    if (Uncompressed(img.format)) {
        px = top.px;
    } else if (img.format == PackFormat::BC1 || img.format == PackFormat::BC2 || img.format == PackFormat::BC3) {
        // decode the top level's blocks into BGRA texels
        std::vector<uint8_t> decoded;
        DecodeDxt(HostFromPackFormat(img.format), top.px, top.pitch, img.width, img.height, 1, decoded);
        px = std::move(decoded);
    } else {
        LOGE("texture dump: %s has no PNG level 0", path.string().c_str());
        return;
    }
    SDL_Surface* s = SDL_CreateSurface(img.width, img.height, SDL_PIXELFORMAT_ARGB8888);
    if (!s) {
        LOGE("texture dump: %s not written", path.string().c_str());
        return;
    }
    uint32_t row = img.width * 4;
    for (uint32_t y = 0; y < img.height; y++)
        std::memcpy((uint8_t*)s->pixels + size_t(y) * s->pitch, &px[size_t(y) * row], row);
    bool ok = SDL_SavePNG(s, path.string().c_str());
    SDL_DestroySurface(s);
    if (!ok) LOGE("texture dump: %s not written", path.string().c_str());
}

// ------------------------------------------------------------------ mipmaps

// one 2x2 box of src, its far row and column clamped to the level's edge
void AverageBox(const Level& src, uint32_t w, uint32_t h, uint32_t x, uint32_t y, uint8_t* out) {
    const uint8_t* row0 = &src.px[size_t(y * 2) * src.pitch];
    const uint8_t* row1 = &src.px[size_t(std::min(y * 2 + 1, h - 1)) * src.pitch];
    uint32_t x0 = x * 2 * 4;
    uint32_t x1 = std::min(x * 2 + 1, w - 1) * 4;
    for (uint32_t c = 0; c < 4; c++) {
        uint32_t sum = row0[x0 + c] + row0[x1 + c] + row1[x0 + c] + row1[x1 + c];
        out[c] = uint8_t((sum + 2) / 4);
    }
}

// a level with only level 0 gets a box filtered chain, so a bigger image does not shimmer at a distance
void AddMipmaps(Image& img) {
    if (img.levels.size() > 1 || !Uncompressed(img.format)) return;
    uint32_t w = img.width;
    uint32_t h = img.height;
    while (w > 1 || h > 1) {
        uint32_t half_w = std::max(w / 2, 1u);
        uint32_t half_h = std::max(h / 2, 1u);
        Level next{std::vector<uint8_t>(size_t(half_w) * half_h * 4), half_w * 4};
        for (uint32_t y = 0; y < half_h; y++) {
            uint8_t* row = &next.px[size_t(y) * next.pitch];
            for (uint32_t x = 0; x < half_w; x++) AverageBox(img.levels.back(), w, h, x, y, row + x * 4);
        }
        img.levels.push_back(std::move(next));
        w = half_w;
        h = half_h;
    }
}

// ------------------------------------------------------------------ loading

void Load(uint64_t key, const fs::path& path, uint32_t revision) {
    Image img;
    bool dds = Ieq(path.extension().string(), ".dds");
    bool ok = dds ? ReadDds(path, img) : ReadPng(path, img);
    // a BC texture's top level is whole blocks
    if (ok && !Uncompressed(img.format) && ((img.width | img.height) & 3)) ok = false;
    if (ok) {
        AddMipmaps(img);
    } else {
        LOGE("texture pack: %s did not load", path.string().c_str());
    }
    std::lock_guard l(g.lock);
    if (revision != g.revision) return;
    if (ok) {
        g.loaded[key] = std::move(img);
    } else {
        g.loaded[key] = std::nullopt;
    }
}

Image Decode(const TextureDesc& d, const uint8_t* guest, const uint32_t* palette) {
    Image img;
    img.format = PackFormatFromHost(Format(d.format).host);
    img.width = d.width;
    img.height = d.height;
    img.levels.resize(d.levels);
    for (uint32_t l = 0; l < d.levels; l++) {
        Level& level = img.levels[l];
        DecodeLevel(d, l, 0, guest, palette, level.px, level.pitch);
    }
    return img;
}

// the settings into g.set; false when none changed
bool LatchSettings() {
    const app::Settings& s = app::Get();
    Latched now{s.custom_textures, s.dump_textures, s.texture_dump_format};
    {
        std::lock_guard l(g.lock);
        if (now == g.set) return false;
    }
    fs::path root = app::ExeDir() / "textures";
    fs::path pack_dir = root / "replacement";
    fs::path dump_dir;
    if (now.dumping) {
        dump_dir = root / "dumps";
        std::error_code ec;
        fs::create_directories(dump_dir, ec);
        fs::create_directories(pack_dir, ec);  // ready for the edited images
        LOGR("texture dump: %s into %s", now.format == kDumpDds ? "DDS" : "PNG", dump_dir.string().c_str());
    }
    {
        std::lock_guard l(g.lock);
        g.set = now;
        g.pack_dir = pack_dir;
        g.dump_dir = dump_dir;
        g.dumping.store(now.dumping);
        g.dump_format.store(now.format);
        // a texture dumped in the other format is dumped again
        g.dumped.clear();
        g.scan_now = true;
        if (!now.replacing) {
            // the renderer releases its pack textures on this reload
            g.files.clear();
            g.pending_set = false;
            g.listed = false;
            g.active.store(false);
            g.revision++;
            g.asked.clear();
            g.loaded.clear();
            g.reload_pending = true;
        }
    }
    g.wake.notify_one();
    return true;
}

// the worker's folder scan: the listing has to settle before it replaces the pack, so a copy in progress is not read
void ScanPack() {
    fs::path pack_dir, dump_dir;
    {
        std::lock_guard l(g.lock);
        if (!g.set.replacing) return;
        pack_dir = g.pack_dir;
        dump_dir = g.dump_dir;
    }
    auto files = ListAll(pack_dir, dump_dir);
    auto now = Clock::now();
    std::lock_guard l(g.lock);
    if (!g.set.replacing) return;
    if (files == g.files) {
        g.pending_set = false;
        return;
    }
    if (!g.pending_set || g.pending != files) {
        g.pending = files;
        g.pending_set = true;
        g.pending_since = now;
        return;
    }
    if (now - g.pending_since < kSettle) return;
    g.files = std::move(files);
    g.pending_set = false;
    g.revision++;
    g.asked.clear();
    g.loaded.clear();
    g.dumped.clear();
    g.active.store(!g.files.empty());
    g.reload_pending = true;
    if (!g.listed) {
        g.listed = true;
        LOGR("texture pack: %zu images", g.files.size());
    }
}

}  // namespace

const char* FormatName(PackFormat f) {
    switch (f) {
        case PackFormat::BC1: return "BC1";
        case PackFormat::BC2: return "BC2";
        case PackFormat::BC3: return "BC3";
        case PackFormat::BC7: return "BC7";
        case PackFormat::BGRA8: return "BGRA8";
        case PackFormat::RGBA8: return "RGBA8";
    }
    return "?";
}

bool Update() {
    StartWorker();
    bool changed = LatchSettings();
    bool reloaded = false;
    {
        std::lock_guard l(g.lock);
        reloaded = g.reload_pending;
        g.reload_pending = false;
    }
    if (changed || reloaded) g.generation.fetch_add(1);
    return reloaded;
}

uint32_t Generation() { return g.generation.load(); }

bool Replacing() { return g.active.load(); }

uint64_t Key(const TextureDesc& d, const FormatInfo& fi, const uint8_t* guest, const uint32_t* palette) {
    if (!g.active.load() && !g.dumping.load()) return 0;
    // cube maps, volumes and depth stay the console's; linear ones are movie frames and the game's own copies
    if (d.cube || d.depth != 1 || d.linear) return 0;
    if (fi.host != Host::BGRA8 && fi.host != Host::BC1 && fi.host != Host::BC2 && fi.host != Host::BC3) return 0;
    uint32_t shape[] = {d.format, d.width, d.height};
    uint64_t key = Hash(guest, LevelSize(d, 0), Hash(shape, sizeof(shape)));
    if (palette) key = Hash(palette, kPaletteBytes, key);
    return key ? key : 1;
}

void Dump(uint64_t key, const TextureDesc& d, const uint8_t* guest, const uint32_t* palette) {
    if (!key || !g.dumping.load()) return;
    fs::path dump_dir;
    bool dds = false;
    {
        std::lock_guard l(g.lock);
        if (g.files.count(key)) return;
        if (!g.dumped.insert(key).second) return;
        dump_dir = g.dump_dir;
        dds = g.dump_format.load() == kDumpDds;
    }
    fs::path path = dump_dir / DumpName(key, d, dds ? "dds" : "png");
    Post([path, dds, img = Decode(d, guest, palette)] {
        if (dds) {
            WriteDds(path, img);
        } else {
            WritePng(path, img);
        }
    });
}

Lookup Take(uint64_t key, Image& out) {
    fs::path path;
    uint32_t revision = 0;
    {
        std::lock_guard l(g.lock);
        auto file = g.files.find(key);
        if (!g.set.replacing || file == g.files.end()) return Lookup::None;
        auto it = g.loaded.find(key);
        if (it != g.loaded.end()) {
            if (!it->second) return Lookup::None;
            out = std::move(*it->second);
            g.loaded.erase(it);
            // the next ask loads it again: a swapped in renderer or a texture made anew
            g.asked.erase(key);
            return Lookup::Ready;
        }
        if (!g.asked.insert(key).second) return Lookup::Loading;
        revision = g.revision;
        path = file->second;
    }
    Post([key, path, revision] { Load(key, path, revision); });
    return Lookup::Loading;
}

}  // namespace gpu::texturedumper
