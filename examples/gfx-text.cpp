// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-text.cpp
//
//  What this file does
//  -------------------
//  Text drawn INTO a picture with the two built-in bitmap fonts: Font5x7
//  (all printable ASCII) and Font3x5 (digits, capitals and . : - + / %),
//  at several scales, aligned left / center / right inside boxes, measured
//  with textWidth() to draw a "badge" that fits its text, and with a drop
//  shadow and an outline made by drawing the text more than once.
//
//      make examples && ./bin/example-gfx-text
//
//  What to learn here
//  ------------------
//  Canvas::text(x, y, ...) draws from a top-left corner and returns the x
//  after the text (so you can continue on the same line); Canvas::text(box,
//  ..., Align) centres vertically and aligns horizontally; textWidth() /
//  textHeight() measure before drawing.  For text in a terminal interface
//  (real characters, not pixels) use gfx::ui::Painter::text instead.
// ============================================================================
#include <iostream>
#include <string>

#include "graphicx/canvas.h"

int main() {
    gfx::Image img(136, 128);  // 136 x 128 pixels -> 136 x 64 characters
    gfx::Canvas c(img);
    c.gradient(gfx::rect(0, 0, img.width(), img.height()), gfx::hex(0x101830), gfx::hex(0x050508), true);

    const gfx::Rgb white = gfx::hex(0xffffff), amber = gfx::hex(0xffb000), cyan = gfx::hex(0x40d0ff);

    // ---- 1. The two fonts at scale 1.  text() returns the x after the
    //         text, so a second call can continue the line in another color.
    int x = c.text(2, 2, "Font5x7: ", amber, gfx::Font::Font5x7);
    c.text(x, 2, "Hello, world!", white, gfx::Font::Font5x7);
    x = c.text(2, 12, "FONT3X5: ", amber, gfx::Font::Font3x5);
    c.text(x, 12, "0123456789 +-/%:.", white, gfx::Font::Font3x5);  // lower case is drawn as capitals

    // ---- 2. Scale: every font pixel becomes scale x scale pixels.
    c.text(2, 20, "x2", cyan, gfx::Font::Font5x7, 2);
    c.text(28, 20, "x3", cyan, gfx::Font::Font5x7, 3);
    c.text(66, 20, "3X5 X2", cyan, gfx::Font::Font3x5, 2);

    // ---- 3. Alignment inside a box: Left, Center, Right; always centred
    //         vertically.  The box also clips: long text is cut at its edge.
    const gfx::Align aligns[3] = {gfx::Align::Left, gfx::Align::Center, gfx::Align::Right};
    const char* names[3] = {"left", "center", "right"};
    for (int i = 0; i < 3; ++i) {
        gfx::Rect box = gfx::rect(2, 46 + i * 12, 132, 11);
        c.fillRect(box, gfx::hex(0x202838));
        c.rect(box, gfx::hex(0x405070));
        c.text(gfx::inset(box, 2), names[i], white, aligns[i]);  // inset: 2 pixels of padding
    }

    // ---- 4. Measuring: textWidth() / textHeight() give the size in pixels,
    //         so a badge can be made exactly as wide as its label.
    const std::string label = "ONLINE";
    int w = gfx::textWidth(label, gfx::Font::Font3x5, 1);
    int h = gfx::textHeight(gfx::Font::Font3x5, 1);
    gfx::Rect badge = gfx::rect(2, 86, w + 8, h + 4);   // 4 pixels of padding left+right, 2 top+bottom
    c.fillRoundRect(badge, 3, gfx::hex(0x30a050));
    c.text(badge, label, white, gfx::Align::Center, gfx::Font::Font3x5);

    // ---- 5. Effects are just repeated drawing: a drop shadow is the text
    //         one pixel down-right in black, an outline is the text drawn at
    //         the eight neighbouring offsets before the real one.
    c.text(3 + 40, 87, "shadow", gfx::hex(0x000000));
    c.text(2 + 40, 86, "shadow", amber);
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx || dy) c.text(4 + dx, 102 + dy, "OUTLINE", gfx::hex(0x000000), gfx::Font::Font5x7, 2);
    c.text(4, 102, "OUTLINE", gfx::hex(0xff4060), gfx::Font::Font5x7, 2);

    std::cout << gfx::render(img);
    return 0;
}
