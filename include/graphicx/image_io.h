// ============================================================================
//  Graphicx - draw pictures, animations and video in a text terminal.
//  C++11, no dependencies (the optional image loader bundles stb_image).
//  https://github.com/solariun/Graphicx
// ----------------------------------------------------------------------------
//  File:   include/graphicx/image_io.h
//  Layer:  Image loading (optional part of the library)
//
//  What this file does
//  -------------------
//  Reads picture files into a gfx::Image: JPEG, PNG, BMP, GIF (first frame),
//  TGA, PSD (composited), HDR, PIC and PNM, via the bundled public-domain
//  stb_image decoder (third_party/stb_image.h).
//
//      gfx::Image photo = gfx::loadImage("photo.jpg");   // throws on error
//
//  How it fits in
//  --------------
//  Separate from graphicx.h so programs that never read files (games,
//  emulators, video players that get frames from elsewhere) don't compile
//  or link the decoder.  Implementation: src/image_io.cpp.
//
//  Contributing
//  ------------
//  Do not edit third_party/stb_image.h; update it as a whole from
//  https://github.com/nothings/stb when needed.  Transparent pixels are
//  blended onto the `background` color (black by default).
//  Picture bytes from outside (radio slideshows, downloads, files sent by
//  others) are hostile until decoded: always check the size against
//  ImageLimits BEFORE the decoder allocates (stbi_info first), keep
//  STBI_MAX_DIMENSIONS in image_io.cpp, and keep the decoder up to date.
//
//  Security
//  --------
//  stb_image is not hardened against malicious files.  For untrusted data
//  pass untrustedImageLimits(): JPEG and PNG only, at most 4096 x 4096 and
//  4 M pixels, so a "decompression bomb" (a tiny file that claims a huge
//  size) is refused before any big allocation and the rarely used decoders
//  (PSD, PIC, HDR, TGA ...) are never reached.  Every decode also runs under
//  a memory budget proportional to the declared size (about 24 bytes a
//  pixel + 8 MB), so compressed data that inflates beyond what the picture
//  needs (a zlib bomb inside a small PNG) fails instead of taking memory.
// ============================================================================
#ifndef GRAPHICX_IMAGE_IO_H
#define GRAPHICX_IMAGE_IO_H

#include <stdexcept>
#include <string>

#include "graphicx.h"

namespace gfx {

// Thrown by loadImage() with a readable message ("cannot open ...",
// "unsupported format", ...).
class ImageError : public std::runtime_error {
public:
    explicit ImageError(const std::string& message) : std::runtime_error(message) {}
};

// Picture formats (combine with |) for ImageLimits::formats.
enum ImageFormat : unsigned {
    FormatJpeg = 1,
    FormatPng = 2,
    FormatBmp = 4,
    FormatGif = 8,
    FormatTga = 16,
    FormatPsd = 32,
    FormatHdr = 64,
    FormatPic = 128,
    FormatPnm = 256,
    FormatAny = 511
};

// What a load accepts.  Checked on the header, before the pixels are
// decoded (no allocation for a picture that is too big).
struct ImageLimits {
    ImageLimits();         // the defaults below
    int maxWidth;          // pixels (default 16384)
    int maxHeight;         // pixels (default 16384)
    long long maxPixels;   // width x height (default 1 << 26, 64 M pixels)
    unsigned formats;      // ImageFormat bits (default FormatAny)
};
// For pictures from outside (radio slideshows, the network): JPEG and PNG
// only, at most 4096 x 4096 pixels and 1 << 22 (4 M) pixels in all.
ImageLimits untrustedImageLimits();

// Which format the bytes look like (by their signature), or 0 when unknown
// (TGA has no signature: it is tried only when allowed).
unsigned detectImageFormat(const void* data, size_t size);

// Loads a picture file.  Transparent areas are blended onto `background`.
// Throws gfx::ImageError when the file cannot be read or decoded, or breaks
// the limits (default ImageLimits()).
Image loadImage(const std::string& path, Rgb background = rgb(0, 0, 0));
Image loadImage(const std::string& path, Rgb background, const ImageLimits& limits);

// Same, from a file already in memory (e.g. downloaded or embedded).
Image loadImageFromMemory(const void* data, size_t size, Rgb background = rgb(0, 0, 0));
Image loadImageFromMemory(const void* data, size_t size, Rgb background, const ImageLimits& limits);

}  // namespace gfx

#endif
