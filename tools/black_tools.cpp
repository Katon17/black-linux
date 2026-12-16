// black_tools: the build-time helpers of black-linux-build, in C++ so the AppImage needs no Python.
// Same behaviour as tools/xdvdfs.py and tools/europe_to_usa.py (kept for the .deb and for reference).
//   black_tools xdvdfs <iso> <name> <out>               one file from the root of an Xbox disc image (XDVDFS)
//   black_tools europe <europe.patch> <europe xbe> <out>  the Europe default.xbe turned into the USA one
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;

[[noreturn]] void Die(const std::string& why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    std::exit(1);
}

Bytes ReadAll(const char* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) Die(std::string("cannot open ") + path);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}

void WriteAll(const char* path, const uint8_t* data, size_t size) {
    std::ofstream o(path, std::ios::binary | std::ios::trunc);
    if (!o) Die(std::string("cannot write ") + path);
    o.write(reinterpret_cast<const char*>(data), std::streamsize(size));
    if (!o) Die(std::string("cannot write ") + path);
}

uint16_t U16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t U32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

std::string Lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

// ------------------------------------------------------------------------------------------------ xdvdfs
int Xdvdfs(const char* iso, const char* name, const char* out) {
    static const char kMagic[] = "MICROSOFT*XBOX*MEDIA";
    std::ifstream f(iso, std::ios::binary);
    if (!f) Die(std::string("cannot open ") + iso);
    std::optional<uint64_t> base;
    uint8_t head[28];
    // game partition, redump, XGD3, XGD1 video offsets
    for (uint64_t part : {uint64_t(0), uint64_t(0x18300000), uint64_t(0xFD90000), uint64_t(0x2080000)}) {
        f.clear();
        f.seekg(std::streamoff(part + 32 * 2048));
        if (f.read(reinterpret_cast<char*>(head), sizeof head) && std::memcmp(head, kMagic, 20) == 0) {
            base = part;
            break;
        }
    }
    if (!base) Die("not an Xbox disc image");
    uint32_t root_sector = U32(head + 20), root_size = U32(head + 24);
    Bytes table(root_size);
    f.clear();
    f.seekg(std::streamoff(*base + uint64_t(root_sector) * 2048));
    f.read(reinterpret_cast<char*>(table.data()), std::streamsize(root_size));
    table.resize(size_t(f.gcount()));

    const std::string want = Lower(name);
    // the directory is a binary tree of entries at 4-byte offsets; walked depth first, left then right
    std::vector<uint32_t> stack{0};
    std::vector<bool> seen(table.size() / 4 + 1, false);
    std::optional<std::pair<uint32_t, uint32_t>> hit;
    while (!stack.empty() && !hit) {
        uint32_t off = stack.back();
        stack.pop_back();
        size_t at = size_t(off) * 4;
        if (at + 14 > table.size() || seen[off]) continue;
        seen[off] = true;
        const uint8_t* e = table.data() + at;
        uint16_t left = U16(e), right = U16(e + 2);
        if (left == 0xFFFF) continue;
        uint8_t nlen = e[13];
        size_t end = std::min(table.size(), at + 14 + nlen);
        std::string entry(reinterpret_cast<const char*>(e + 14), end - (at + 14));
        if (Lower(entry) == want) {
            hit = std::make_pair(U32(e + 4), U32(e + 8));
            break;
        }
        if (right) stack.push_back(right);
        if (left) stack.push_back(left);
    }
    if (!hit) Die(want + " not found");
    Bytes data(hit->second);
    f.clear();
    f.seekg(std::streamoff(*base + uint64_t(hit->first) * 2048));
    f.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size()));
    data.resize(size_t(f.gcount()));
    WriteAll(out, data.data(), data.size());
    std::printf("wrote %s %zu bytes from partition at 0x%llx\n", out, data.size(), (unsigned long long)*base);
    return 0;
}

// ------------------------------------------------------------------------------------------------ europe
struct Reader {
    const Bytes& data;
    size_t at = 0;
    bool failed = false;
    bool Done() const { return at == data.size(); }
    uint8_t Byte() {
        if (at == data.size()) {
            failed = true;
            return 0;
        }
        return data[at++];
    }
    // 7 bits a byte, low first
    uint64_t Number() {
        uint64_t n = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            uint8_t b = Byte();
            n |= uint64_t(b & 0x7F) << shift;
            if (b < 0x80) return n;
        }
        failed = true;
        return 0;
    }
};

Bytes Convert(const Bytes& patch, const Bytes& src) {
    Reader p{patch};
    uint64_t read = 0;
    Bytes out;
    out.reserve(src.size());
    while (!p.Done()) {
        uint64_t copy = p.Number();
        if (read > src.size() || copy > src.size() - read) throw std::runtime_error("patch does not fit this xbe");
        size_t start = out.size();
        out.insert(out.end(), src.begin() + std::ptrdiff_t(read), src.begin() + std::ptrdiff_t(read + copy));
        uint64_t at = 0;
        for (uint64_t i = 0, n = p.Number(); i < n; i++) {
            if (p.failed) break;
            at += p.Number();
            if (at >= copy) throw std::runtime_error("patch change past its block");
            out[start + at] = uint8_t(out[start + at] + p.Byte());
            at++;
        }
        for (uint64_t i = 0, n = p.Number(); i < n; i++) {
            if (p.failed) break;
            out.push_back(p.Byte());
        }
        uint64_t end = read + copy;
        uint64_t move = p.Number();
        uint64_t distance = move >> 1;
        if (distance > src.size()) throw std::runtime_error("patch move out of range");
        if (!(move & 1)) {
            read = end + distance;
        } else {
            if (distance >= end) throw std::runtime_error("patch move out of range");
            read = end - distance - 1;
        }
        if (p.failed) throw std::runtime_error("patch cut short");
    }
    return out;
}

int Europe(const char* patch_path, const char* src_path, const char* out) {
    Bytes patch = ReadAll(patch_path), src = ReadAll(src_path), result;
    try {
        result = Convert(patch, src);
    } catch (const std::exception& e) {
        Die(e.what());
    }
    WriteAll(out, result.data(), result.size());
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "xdvdfs" && argc == 5) return Xdvdfs(argv[2], argv[3], argv[4]);
    if (cmd == "europe" && argc == 5) return Europe(argv[2], argv[3], argv[4]);
    std::fprintf(stderr,
                 "usage: black_tools xdvdfs <iso> <name> <out>\n"
                 "       black_tools europe <europe.patch> <europe default.xbe> <out>\n");
    return 2;
}
