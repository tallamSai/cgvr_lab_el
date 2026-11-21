#include "Assets/Images.hpp"
#define STBI_ONLY_HDR
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
namespace rs {
namespace {
std::vector<unsigned char> readBytes(const fs::path &p) {
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    const auto size = in.tellg();
    if (size < 1 || size > 256 * 1024 * 1024)
        throw std::runtime_error("Unreadable or oversized texture: " + p.string());
    std::vector<unsigned char> data(static_cast<size_t>(size));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char *>(data.data()), size))
        throw std::runtime_error("Incomplete read: " + p.string());
    return data;
}
template <class T> T field(const std::vector<unsigned char> &d, size_t i) {
    if (i > d.size() || sizeof(T) > d.size() - i)
        throw std::runtime_error("Truncated KTX2 header");
    T v;
    std::memcpy(&v, d.data() + i, sizeof v);
    return v;
}
Image readKtx(const fs::path &p, bool srgb, bool normal) {
    Image im;
    im.name = p.string();
    im.srgb = srgb;
    im.bytes = readBytes(p);
    auto &b = im.bytes;
    constexpr unsigned char magic[] = {0xab, 'K', 'T', 'X', ' ', '2', '0', 0xbb, 13, 10, 26, 10};
    if (b.size() < 80 || std::memcmp(magic, b.data(), 12))
        throw std::runtime_error("Bad KTX2: " + im.name);
    auto u = [&](size_t n) { return field<uint32_t>(b, n); };
    const auto expected = normal ? 141u : srgb ? 146u : 145u; // Vulkan BC5_UNORM, BC7_SRGB and BC7_UNORM.
    if (u(12) != expected || u(16) != 1 || u(28) || u(32) || u(36) != 1 || u(44))
        throw std::runtime_error("KTX2 role, dimension or supercompression mismatch: " + im.name);
    if (!u(20) || !u(24) || u(20) > 16384 || u(24) > 16384 || !u(40) || u(40) > 15)
        throw std::runtime_error("Invalid KTX2 dimensions: " + im.name);
    im.width = u(20);
    im.height = u(24);
    im.format = normal ? Pixels::BC5 : Pixels::BC7;
    unsigned maxLevels = 1;
    for (auto n = std::max(im.width, im.height); n > 1; n >>= 1)
        ++maxLevels;
    if (u(40) > maxLevels)
        throw std::runtime_error("Too many mip levels: " + im.name);
    for (unsigned i = 0; i < u(40); ++i) {
        const auto o = field<uint64_t>(b, 80 + 24 * i), s = field<uint64_t>(b, 88 + 24 * i);
        size_t w = std::max(1, im.width >> i), h = std::max(1, im.height >> i);
        if (s != ((w + 3) / 4) * ((h + 3) / 4) * 16 || o > b.size() || s > b.size() - o ||
            field<uint64_t>(b, 96 + 24 * i) != s)
            throw std::runtime_error("Invalid KTX2 mip payload: " + im.name);
        im.levels.push_back({static_cast<size_t>(o), static_cast<size_t>(s)});
    }
    return im;
}
} // namespace
Image decodeImage(const unsigned char *bytes, size_t length, bool srgb, const std::string &name) {
    Image im;
    im.srgb = srgb;
    im.name = name;
    int channels = 0;
    if (length > INT_MAX ||
        !stbi_info_from_memory(bytes, static_cast<int>(length), &im.width, &im.height, &channels) ||
        im.width > 16384 || im.height > 16384 || uint64_t(im.width) * im.height > 67108864)
        throw std::runtime_error("Invalid image: " + name);
    std::unique_ptr<unsigned char, decltype(&stbi_image_free)> data(
        stbi_load_from_memory(bytes, static_cast<int>(length), &im.width, &im.height, &channels, 4),
        stbi_image_free);
    if (!data)
        throw std::runtime_error("Image decode failed: " + name);
    im.bytes.assign(data.get(), data.get() + size_t(im.width) * im.height * 4);
    return im;
}
Image readImage(const fs::path &p, bool srgb, bool normal) {
    fs::path cooked = p;
    cooked.replace_extension(".ktx2");
    if (fs::exists(cooked)) {
        // An image reused in different roles can require a different transfer function.
        std::ifstream f(cooked, std::ios::binary);
        uint32_t fmt{};
        f.seekg(12);
        f.read(reinterpret_cast<char *>(&fmt), 4);
        if (fmt == (normal ? 141u : srgb ? 146u : 145u) || p == cooked)
            return readKtx(cooked, srgb, normal);
    }
    auto bytes = readBytes(p);
    return decodeImage(bytes.data(), bytes.size(), srgb, p.string());
}
} // namespace rs
