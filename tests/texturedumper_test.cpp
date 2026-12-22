// Behavioral tests for the native texture pack loader. The test compiles the module directly so the
// file readers and the mip chain can be checked without a window, a GPU or a game image.
#include "gpu/texturedumper.cpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

namespace app {

Settings& Get() {
    static Settings s;
    return s;
}

std::filesystem::path ExeDir() {
    static std::filesystem::path dir = std::filesystem::temp_directory_path() / "black-texturedumper-test";
    return dir;
}

}  // namespace app

namespace logx {

void Write(Level, const char*, ...) {}

}  // namespace logx

namespace gpu {

uint64_t Hash(const void* p, size_t n, uint64_t h) {
    const auto* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

const FormatInfo& Format(uint32_t) {
    static FormatInfo f{"BGRA8", 4, false, false, false, Host::BGRA8};
    return f;
}

uint32_t LevelSize(const TextureDesc& d, uint32_t) { return d.width * d.height * 4; }

void DecodeLevel(const TextureDesc&, uint32_t, uint32_t, const uint8_t*, const uint32_t*, std::vector<uint8_t>&,
                 uint32_t&) {}

void DecodeDxt(Host, const std::vector<uint8_t>&, uint32_t, uint32_t, uint32_t, uint32_t,
               std::vector<uint8_t>&) {}

}  // namespace gpu

namespace {

int failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

std::filesystem::path TempDir() {
    auto dir = app::ExeDir();
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    return dir;
}

void WriteFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

void TestKeyInName() {
    using gpu::texturedumper::KeyInName;
    Check(KeyInName("0123456789abcdef") == 0x0123456789abcdefull, "key in a bare stem");
    Check(KeyInName("256x256_0123456789ABCDEF_DXT5") == 0x0123456789abcdefull, "key in a decorated stem");
    Check(KeyInName("no-key-here") == 0, "a stem without a key");
    Check(KeyInName("0123456789abcde") == 0, "15 hex digits is not a key");
}

void TestDdsDxt1() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::vector<uint8_t> f(128 + 8, 0);
    Write32(f, 0, FourCC("DDS "));
    Write32(f, 8, kDdsdRequired | kDdsdMipCount);
    Write32(f, 12, 4);
    Write32(f, 16, 4);
    Write32(f, 28, 1);
    Write32(f, 80, kDdpfFourCC);
    Write32(f, 84, FourCC("DXT1"));
    auto path = dir / "dxt1.dds";
    WriteFile(path, f);
    Image img;
    Check(ReadDds(path, img), "DXT1 DDS loads");
    Check(img.format == PackFormat::BC1, "DXT1 maps to BC1");
    Check(img.width == 4 && img.height == 4, "DXT1 dimensions");
    Check(img.levels.size() == 1 && img.levels[0].px.size() == 8 && img.levels[0].pitch == 8, "DXT1 level 0");
}

void TestDdsBgra8() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::vector<uint8_t> f(128 + 4 * 4 * 4, 0);
    Write32(f, 0, FourCC("DDS "));
    Write32(f, 8, kDdsdRequired | kDdsdMipCount);
    Write32(f, 12, 4);
    Write32(f, 16, 4);
    Write32(f, 28, 1);
    Write32(f, 80, kDdpfRgb | kDdpfAlphaPixels);
    Write32(f, 88, 32);
    Write32(f, 92, kRedOfBgra);
    Write32(f, 96, kGreenMask);
    Write32(f, 100, kBlueOfBgra);
    Write32(f, 104, kAlphaMask);
    auto path = dir / "bgra.dds";
    WriteFile(path, f);
    Image img;
    Check(ReadDds(path, img), "BGRA8 DDS loads");
    Check(img.format == PackFormat::BGRA8, "BGRA8 maps to BGRA8");
    Check(img.levels.size() == 1 && img.levels[0].px.size() == 64 && img.levels[0].pitch == 16, "BGRA8 level 0");
}

void TestDdsDx10Bc7() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::vector<uint8_t> f(148 + 16, 0);
    Write32(f, 0, FourCC("DDS "));
    Write32(f, 8, kDdsdRequired | kDdsdMipCount);
    Write32(f, 12, 4);
    Write32(f, 16, 4);
    Write32(f, 28, 1);
    Write32(f, 80, kDdpfFourCC);
    Write32(f, 84, FourCC("DX10"));
    Write32(f, 128, 7);  // DXGI_FORMAT_BC7_UNORM
    auto path = dir / "bc7.dds";
    WriteFile(path, f);
    Image img;
    Check(ReadDds(path, img), "DX10 BC7 DDS loads");
    Check(img.format == PackFormat::BC7, "DX10 format 7 maps to BC7");
    Check(img.levels.size() == 1 && img.levels[0].px.size() == 16, "BC7 level 0");
}

void TestDdsShortFile() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::vector<uint8_t> f(128, 0);
    Write32(f, 0, FourCC("DDS "));
    Write32(f, 8, kDdsdRequired | kDdsdMipCount);
    Write32(f, 12, 8);
    Write32(f, 16, 8);
    Write32(f, 28, 2);
    Write32(f, 80, kDdpfFourCC);
    Write32(f, 84, FourCC("DXT1"));
    auto path = dir / "short.dds";
    WriteFile(path, f);
    Image img;
    Check(!ReadDds(path, img), "a DDS without its first level is rejected");
}

void TestPng() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    SDL_Surface* s = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_ARGB8888);
    Check(s != nullptr, "SDL surface for the PNG test");
    if (!s) return;
    auto* px = static_cast<uint8_t*>(s->pixels);
    // ARGB8888 memory is B,G,R,A
    px[0] = 10;
    px[1] = 20;
    px[2] = 30;
    px[3] = 255;
    px[4] = 40;
    px[5] = 50;
    px[6] = 60;
    px[7] = 255;
    auto path = dir / "pixels.png";
    Check(SDL_SavePNG(s, path.string().c_str()), "PNG saved");
    SDL_DestroySurface(s);
    Image img;
    Check(ReadPng(path, img), "PNG loads");
    Check(img.format == PackFormat::BGRA8 && img.width == 2 && img.height == 2, "PNG shape");
    Check(img.levels.size() == 1 && img.levels[0].px.size() == 16 && img.levels[0].pitch == 8, "PNG level 0");
    Check(img.levels[0].px[0] == 10 && img.levels[0].px[1] == 20 && img.levels[0].px[2] == 30 &&
              img.levels[0].px[3] == 255,
          "PNG channel order is B,G,R,A");
}

void TestMipmaps() {
    using namespace gpu::texturedumper;
    Image img;
    img.format = PackFormat::BGRA8;
    img.width = 4;
    img.height = 4;
    img.levels.resize(1);
    img.levels[0].pitch = 16;
    img.levels[0].px.resize(64);
    for (size_t i = 0; i < img.levels[0].px.size(); i += 4) {
        img.levels[0].px[i + 0] = 0;
        img.levels[0].px[i + 1] = 0;
        img.levels[0].px[i + 2] = 0;
        img.levels[0].px[i + 3] = 255;
    }
    // one red texel at (0,0), everything else blue
    img.levels[0].px[0] = 0;
    img.levels[0].px[1] = 0;
    img.levels[0].px[2] = 255;
    img.levels[0].px[3] = 255;
    for (size_t i = 4; i < img.levels[0].px.size(); i += 4) {
        img.levels[0].px[i + 0] = 255;
        img.levels[0].px[i + 1] = 0;
        img.levels[0].px[i + 2] = 0;
        img.levels[0].px[i + 3] = 255;
    }
    AddMipmaps(img);
    Check(img.levels.size() == 3, "4x4 gets three mip levels");
    Check(img.levels[1].pitch == 8 && img.levels[1].px.size() == 16, "2x2 level shape");
    Check(img.levels[2].pitch == 4 && img.levels[2].px.size() == 4, "1x1 level shape");
    // the 2x2 box at (0,0) is red + three blue: B=191, R=64
    Check(img.levels[1].px[0] == 191 && img.levels[1].px[2] == 64, "2x2 box average");
}

void TestListAll() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::filesystem::create_directories(dir / "replacement" / "sub");
    std::filesystem::create_directories(dir / "dumps");
    WriteFile(dir / "replacement" / "0123456789abcdef.dds", {});
    WriteFile(dir / "replacement" / "sub" / "fedcba9876543210.png", {});
    WriteFile(dir / "replacement" / "not-a-key.dds", {});
    WriteFile(dir / "dumps" / "1111111111111111.dds", {});
    auto files = ListAll(dir / "replacement", dir / "dumps");
    Check(files.size() == 3, "three keyed images are listed recursively");
    Check(files.count(0x0123456789abcdefull) == 1, "replacement key");
    Check(files.count(0xfedcba9876543210ull) == 1, "nested replacement key");
    Check(files.count(0x1111111111111111ull) == 1, "dump key");
}

void TestTakeRoundTrip() {
    using namespace gpu::texturedumper;
    auto dir = TempDir();
    std::vector<uint8_t> f(128 + 8, 0);
    Write32(f, 0, FourCC("DDS "));
    Write32(f, 8, kDdsdRequired | kDdsdMipCount);
    Write32(f, 12, 4);
    Write32(f, 16, 4);
    Write32(f, 28, 1);
    Write32(f, 80, kDdpfFourCC);
    Write32(f, 84, FourCC("DXT1"));
    for (size_t i = 128; i < f.size(); i++) f[i] = uint8_t(i);
    const uint64_t key = 0x0123456789abcdefull;
    std::filesystem::create_directories(dir / "textures" / "replacement");
    WriteFile(dir / "textures" / "replacement" / "0123456789abcdef.dds", f);

    app::Settings& s = app::Get();
    s.custom_textures = true;
    s.dump_textures = false;
    s.texture_dump_format = 0;
    Update();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!Replacing() && std::chrono::steady_clock::now() < deadline) {
        Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    Check(Replacing(), "worker lists the pack after the settle window");
    // the worker requested a reload when the listing changed; consume it so the next call is idle
    Update();

    Image out;
    Check(Take(0x1111111111111111ull, out) == Lookup::None, "unknown key is not in the pack");
    Check(Take(key, out) == Lookup::Loading, "known key starts a worker load");
    bool ready = false;
    while (std::chrono::steady_clock::now() < deadline) {
        Lookup l = Take(key, out);
        if (l == Lookup::Ready) {
            ready = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    Check(ready, "worker loads the DDS");
    Check(out.format == PackFormat::BC1 && out.width == 4 && out.height == 4, "loaded image shape");
    Check(out.levels.size() == 1 && out.levels[0].px.size() == 8 && out.levels[0].px[0] == 128 &&
              out.levels[0].px[7] == 135,
          "loaded payload bytes");
    Check(Take(key, out) == Lookup::Loading, "a second ask reloads after Ready consumed the image");

    // turn replacement off: the next Update must stop offering the pack
    s.custom_textures = false;
    Update();
    Check(!Replacing(), "replacement off deactivates the pack");
    Check(Take(key, out) == Lookup::None, "replacement off stops lookups");
}

void TestKeyGate() {
    using namespace gpu::texturedumper;
    using gpu::FormatInfo;
    using gpu::Host;
    using gpu::TextureDesc;
    app::Settings& s = app::Get();
    s.custom_textures = false;
    s.dump_textures = true;
    s.texture_dump_format = 0;
    Update();
    TextureDesc d;
    d.format = 0x1234;
    d.width = 4;
    d.height = 4;
    FormatInfo fi{"BGRA8", 4, false, false, false, Host::BGRA8};
    uint8_t guest[16] = {};
    Check(Key(d, fi, guest, nullptr) != 0, "dumping alone still keys a texture");
    uint32_t palette[256] = {};
    Check(Key(d, fi, guest, palette) != Key(d, fi, guest, nullptr), "a palette changes the key");
    s.dump_textures = false;
    Update();
    Check(Key(d, fi, guest, nullptr) == 0, "neither mode gives no key");
}

}  // namespace

int main() {
    TestKeyInName();
    TestDdsDxt1();
    TestDdsBgra8();
    TestDdsDx10Bc7();
    TestDdsShortFile();
    TestPng();
    TestMipmaps();
    TestListAll();
    TestTakeRoundTrip();
    TestKeyGate();
    std::error_code ec;
    std::filesystem::remove_all(app::ExeDir(), ec);
    if (failures) {
        std::fprintf(stderr, "%d test(s) failed\n", failures);
        return 1;
    }
    std::printf("texturedumper tests passed\n");
    return 0;
}
