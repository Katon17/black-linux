#pragma once
#include <cstdint>
#include <vector>

#include "gpu/texture.h"

// HD texture replacement packs and dumping of the game's own textures.
// Pack images are .dds/.png files under textures/replacement whose file name holds the
// texture key as a 16 hex digit token; dumps land in textures/dumps with the same key.
// PackFormat: BC1/BC2/BC3/BC7 are block compressed, BGRA8/RGBA8 are 32-bit uncompressed.
namespace gpu::texturedumper {

enum class PackFormat : uint8_t { BC1, BC2, BC3, BC7, BGRA8, RGBA8 };

struct Level {
    std::vector<uint8_t> px;
    uint32_t pitch = 0;
};

struct Image {
    PackFormat format = PackFormat::BGRA8;
    uint32_t width = 0, height = 0;
    std::vector<Level> levels;
};

// Take's answer: no pack image for the key, one is still loading on the worker, or out now holds it
enum class Lookup { None, Loading, Ready };

const char* FormatName(PackFormat f);
// latches the texture settings; true only when the pack file list changed (release pack textures then)
bool Update();
uint32_t Generation();
bool Replacing();
// the pack/dump name for a texture's level 0 bytes, 0 when neither replacing nor dumping applies
uint64_t Key(const TextureDesc& d, const FormatInfo& fi, const uint8_t* guest, const uint32_t* palette);
void Dump(uint64_t key, const TextureDesc& d, const uint8_t* guest, const uint32_t* palette);
Lookup Take(uint64_t key, Image& out);

}  // namespace gpu::texturedumper
