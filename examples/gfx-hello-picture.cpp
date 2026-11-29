// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-hello-picture.cpp
//
//  What this file does
//  -------------------
//  The "hello world" of pictures: make an Image, draw on it with a Canvas,
//  print it.  The interesting part is five lines long (marked below).
//
//      make examples && ./bin/example-gfx-hello-picture
//      ./bin/example-gfx-hello-picture > hello.txt && cat hello.txt
//
//  What to learn here
//  ------------------
//  gfx::Image is the picture, gfx::Canvas draws on it, gfx::render() turns
//  it into text you can print, pipe or save.  Nothing else is needed.
//  Next: gfx-shapes.cpp (every drawing call), docs/GRAPHICS.md (the guide).
// ============================================================================
#include <iostream>

#include "graphicx/canvas.h"  // gfx::Canvas, also brings graphicx.h and color.h

int main() {
    // ---- the five lines --------------------------------------------------
    gfx::Image picture(64, 32);                                  // 64 x 32 pixels, black
    gfx::Canvas canvas(picture);                                 // a "pen" for that picture
    canvas.gradient(gfx::rect(0, 0, 64, 32), gfx::Colormap::Turbo);  // rainbow, left to right
    canvas.fillCircle(32, 16, 12, gfx::hex(0xffffff));           // a white disc in the middle
    std::cout << gfx::render(picture);                           // picture -> text -> screen
    // -----------------------------------------------------------------------
    //
    // gfx::render() uses one character per pixel horizontally and stacks two
    // pixels per character vertically (the "▀" half block with a foreground
    // and a background color), so 64 x 32 pixels print as 64 x 16
    // characters.  Characters are about twice as tall as they are wide, so
    // the circle stays round.
    return 0;
}
