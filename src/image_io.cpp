// ============================================================================
//  Graphicx - draw pictures, animations and video in a text terminal.
//  C++11, no dependencies (the optional image loader bundles stb_image).
//  https://github.com/solariun/Graphicx
// ----------------------------------------------------------------------------
//  File:   src/image_io.cpp
//  Layer:  Image loading (optional part of the library)
//
//  What this file does
//  -------------------
//  Implements gfx::loadImage() / loadImageFromMemory() on top of stb_image:
//  decodes to 4 channels (RGBA), blends alpha onto the background color and
//  copies the result into a gfx::Image.
//
//  How it fits in
//  --------------
//  This is the only file that compiles third_party/stb_image.h (with
//  STB_IMAGE_IMPLEMENTATION).  Build it with -isystem third_party so the
//  decoder's own code does not trigger your project's warnings.
//
//  Contributing
//  ------------
//  stb_image returns 8 bits per channel for every format it supports
//  (16-bit PNGs and HDR are converted), so nothing else needs to change when
//  stb_image is updated.
//  Every load reads the header first (stbi_info_from_memory) and refuses
//  sizes beyond ImageLimits before the decoder allocates anything; then the
//  decode runs under a byte budget for its allocations (StbBudget), so data
//  that inflates without end (a zlib/JPEG bomb) fails instead of taking
//  memory.  Keep both, and keep STBI_MAX_DIMENSIONS as the decoder's own
//  hard limit.
// ============================================================================
#include "graphicx/image_io.h"

#include <climits>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>

// Every allocation stb_image makes goes through these, against a per-load
// byte budget (per thread): a picture whose header is within the limits but
// whose compressed data expands without end (a zlib or JPEG "bomb") fails
// with an out-of-memory error instead of taking gigabytes.
namespace {
thread_local size_t gStbBudget = 0;  // bytes; 0 = no budget
thread_local size_t gStbUsed = 0;
const size_t kStbHeader = 16;  // the block's size, kept in front (alignment kept)
}  // namespace

static void* gfxStbMalloc(size_t n) {
    if (gStbBudget && (n > gStbBudget || gStbUsed > gStbBudget - n)) return 0;
    unsigned char* p = static_cast<unsigned char*>(std::malloc(n + kStbHeader));
    if (!p) return 0;
    std::memcpy(p, &n, sizeof(n));
    gStbUsed += n;
    return p + kStbHeader;
}

static void gfxStbFree(void* q) {
    if (!q) return;
    unsigned char* p = static_cast<unsigned char*>(q) - kStbHeader;
    size_t n;
    std::memcpy(&n, p, sizeof(n));
    gStbUsed = gStbUsed >= n ? gStbUsed - n : 0;
    std::free(p);
}

static void* gfxStbRealloc(void* q, size_t n) {
    if (!q) return gfxStbMalloc(n);
    size_t old;
    std::memcpy(&old, static_cast<unsigned char*>(q) - kStbHeader, sizeof(old));
    if (n > old && gStbBudget && (n - old > gStbBudget || gStbUsed > gStbBudget - (n - old))) return 0;
    unsigned char* p = static_cast<unsigned char*>(std::realloc(static_cast<unsigned char*>(q) - kStbHeader, n + kStbHeader));
    if (!p) return 0;
    std::memcpy(p, &n, sizeof(n));
    gStbUsed = gStbUsed - old + n;
    return p + kStbHeader;
}

#define STBI_MALLOC(sz) gfxStbMalloc(sz)
#define STBI_REALLOC(p, newsz) gfxStbRealloc(p, newsz)
#define STBI_FREE(p) gfxStbFree(p)

#define STB_IMAGE_IMPLEMENTATION
#define STBI_FAILURE_USERMSG        // readable error messages
#define STBI_MAX_DIMENSIONS 16384   // the decoder refuses anything larger, whatever the limits
#include "stb_image.h"

namespace gfx {

ImageLimits::ImageLimits() : maxWidth(16384), maxHeight(16384), maxPixels(1LL << 26), formats(FormatAny) {}

ImageLimits untrustedImageLimits() {
    ImageLimits l;
    l.maxWidth = 4096;
    l.maxHeight = 4096;
    l.maxPixels = 1LL << 22;
    l.formats = FormatJpeg | FormatPng;
    return l;
}

unsigned detectImageFormat(const void* data, size_t size) {
    const unsigned char* d = static_cast<const unsigned char*>(data);
    if (!d) return 0;
    if (size >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) return FormatJpeg;
    if (size >= 8 && std::memcmp(d, "\x89PNG\r\n\x1a\n", 8) == 0) return FormatPng;
    if (size >= 6 && (std::memcmp(d, "GIF87a", 6) == 0 || std::memcmp(d, "GIF89a", 6) == 0)) return FormatGif;
    if (size >= 2 && d[0] == 'B' && d[1] == 'M') return FormatBmp;
    if (size >= 4 && std::memcmp(d, "8BPS", 4) == 0) return FormatPsd;
    if (size >= 6 && (std::memcmp(d, "#?RGBE", 6) == 0 || (size >= 10 && std::memcmp(d, "#?RADIANCE", 10) == 0))) return FormatHdr;
    if (size >= 4 && d[0] == 0x53 && d[1] == 0x80 && d[2] == 0xF6 && d[3] == 0x34) return FormatPic;
    if (size >= 2 && d[0] == 'P' && (d[1] == '5' || d[1] == '6')) return FormatPnm;
    return 0;
}

namespace {

// Checks the format and the size in the header against `limits` before
// anything is decoded; throws ImageError.
long long checkLimits(const unsigned char* data, size_t size, const ImageLimits& limits, const std::string& what) {
    if (!data || size == 0) throw ImageError(what + ": no data");
    if (size > static_cast<size_t>(INT_MAX)) throw ImageError(what + ": too large (over 2 GB)");
    const unsigned format = detectImageFormat(data, size);
    if (format == 0 ? !(limits.formats & FormatTga) : !(limits.formats & format))
        throw ImageError(what + (format == 0 ? ": unknown or not allowed picture format" : ": picture format not allowed"));
    int w = 0, h = 0, comp = 0;
    if (!stbi_info_from_memory(data, static_cast<int>(size), &w, &h, &comp)) {
        const char* reason = stbi_failure_reason();
        throw ImageError(what + ": " + (reason ? reason : "cannot decode"));
    }
    if (w <= 0 || h <= 0 || w > limits.maxWidth || h > limits.maxHeight ||
        static_cast<long long>(w) * static_cast<long long>(h) > limits.maxPixels)
        throw ImageError(what + ": picture too large (" + std::to_string(w) + " x " + std::to_string(h) + ")");
    return static_cast<long long>(w) * h;
}

// The budget for one decode of `pixels` pixels: the RGBA result and the
// decoder's work buffers (a PNG's inflated rows, a JPEG's planes and
// upsampling), with room to spare; set for the decode, cleared after.
struct StbBudget {
    explicit StbBudget(long long pixels) {
        gStbUsed = 0;
        gStbBudget = static_cast<size_t>(pixels) * 24 + (8u << 20);
    }
    ~StbBudget() { gStbBudget = 0; }
};

// Wraps stb_image's result: RGBA pixels -> Image, alpha blended.
Image fromStb(unsigned char* pixels, int width, int height, Rgb background, const std::string& what) {
    if (!pixels) {
        const char* reason = stbi_failure_reason();
        throw ImageError(what + ": " + (reason ? reason : "cannot decode"));
    }
    if (width <= 0 || height <= 0) {
        stbi_image_free(pixels);
        throw ImageError(what + ": empty picture");
    }
    Image image(width, height);
    const unsigned char* p = pixels;
    for (int y = 0; y < height; ++y) {
        Rgb* out = image.row(y);
        for (int x = 0; x < width; ++x, p += 4) {
            unsigned a = p[3];
            out[x] = rgb(static_cast<std::uint8_t>((p[0] * a + background.r * (255 - a) + 127) / 255),
                         static_cast<std::uint8_t>((p[1] * a + background.g * (255 - a) + 127) / 255),
                         static_cast<std::uint8_t>((p[2] * a + background.b * (255 - a) + 127) / 255));
        }
    }
    stbi_image_free(pixels);
    return image;
}

}  // namespace

Image loadImage(const std::string& path, Rgb background) { return loadImage(path, background, ImageLimits()); }

Image loadImage(const std::string& path, Rgb background, const ImageLimits& limits) {
    // Read the whole file, then decode from memory: the header checked is
    // the one decoded (no second open of a file that may have changed).
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) throw ImageError(path + ": cannot open");
    std::vector<unsigned char> bytes;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        if (bytes.size() + n > static_cast<size_t>(INT_MAX)) {
            std::fclose(f);
            throw ImageError(path + ": too large (over 2 GB)");
        }
        bytes.insert(bytes.end(), buf, buf + n);
    }
    const bool failed = std::ferror(f) != 0;
    std::fclose(f);
    if (failed) throw ImageError(path + ": cannot read");
    if (bytes.empty()) throw ImageError(path + ": empty file");
    const long long count = checkLimits(&bytes[0], bytes.size(), limits, path);
    int width = 0, height = 0, channels = 0;
    unsigned char* pixels;
    {
        StbBudget budget(count);
        pixels = stbi_load_from_memory(&bytes[0], static_cast<int>(bytes.size()), &width, &height, &channels, 4);
    }
    return fromStb(pixels, width, height, background, path);
}

Image loadImageFromMemory(const void* data, size_t size, Rgb background) {
    return loadImageFromMemory(data, size, background, ImageLimits());
}

Image loadImageFromMemory(const void* data, size_t size, Rgb background, const ImageLimits& limits) {
    const unsigned char* d = static_cast<const unsigned char*>(data);
    const long long count = checkLimits(d, size, limits, "image in memory");
    int width = 0, height = 0, channels = 0;
    unsigned char* pixels;
    {
        StbBudget budget(count);
        pixels = stbi_load_from_memory(d, static_cast<int>(size), &width, &height, &channels, 4);
    }
    return fromStb(pixels, width, height, background, "image in memory");
}

}  // namespace gfx
