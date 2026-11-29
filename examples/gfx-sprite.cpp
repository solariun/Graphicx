// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-sprite.cpp
//
//  What this file does
//  -------------------
//  Pixel-art sprites over a background: a little ghost you steer with the
//  arrow keys, three coins that bounce around on their own, and a
//  half-transparent cloud drifting in front of everything.  Full screen,
//  30 frames per second.
//
//      make examples && ./bin/example-gfx-sprite
//
//  Keys:  arrows = move the ghost   q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  * Sprites from text: each character of a small "drawing" is one pixel.
//  * Canvas::drawSprite(img, x, y, transparentColor) skips the pixels of the
//    transparent color (here magenta), so the background shows through.
//  * Canvas::pixel(x, y, color, alpha) blends one pixel: used for the
//    see-through cloud and the shadow.  (Canvas::drawImage(img, x, y,
//    alpha) blends a whole rectangular image the same way.)
//  * The background is drawn ONCE into its own Image; every frame starts by
//    copying it (drawImage) and then adds the sprites - much cheaper than
//    redrawing the scenery.
//  * Filter::Nearest keeps the pixel art crisp when the picture is scaled.
// ============================================================================
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/terminal.h"

namespace {

const gfx::Rgb kTransparent = {255, 0, 255};  // magenta = "no pixel here"

// Builds an Image from rows of characters: '.' is transparent, the others
// are looked up in a tiny palette.
gfx::Image spriteFromText(const std::vector<std::string>& rows) {
    gfx::Image img(static_cast<int>(rows[0].size()), static_cast<int>(rows.size()), kTransparent);
    for (size_t y = 0; y < rows.size(); ++y) {
        for (size_t x = 0; x < rows[y].size(); ++x) {
            gfx::Rgb c = kTransparent;
            switch (rows[y][x]) {
                case 'W': c = gfx::hex(0xf0f0ff); break;  // white
                case 'G': c = gfx::hex(0xa0a0c0); break;  // grey shade
                case 'K': c = gfx::hex(0x101020); break;  // black (eyes)
                case 'B': c = gfx::hex(0x3080ff); break;  // blue (pupils)
                case 'Y': c = gfx::hex(0xffd000); break;  // gold
                case 'O': c = gfx::hex(0xc08000); break;  // dark gold
                default: break;                           // '.' stays transparent
            }
            img.set(static_cast<int>(x), static_cast<int>(y), c);
        }
    }
    return img;
}

// The scenery: night sky, moon, hills.  Drawn once per terminal size.
void drawBackground(gfx::Image& bg) {
    gfx::Canvas c(bg);
    // Colors chosen close to 256-palette entries, so the scene looks the
    // same with and without truecolor.
    c.gradient(gfx::rect(0, 0, bg.width(), bg.height()), gfx::hex(0x00005f), gfx::hex(0x5f00af), true);
    c.fillCircle(bg.width() * 4 / 5, bg.height() / 5, 7, gfx::hex(0xfff0c0));
    c.fillCircle(bg.width() * 4 / 5 + 3, bg.height() / 5 - 2, 6, gfx::hex(0x00005f));  // crescent: cover part of it
    int ground = bg.height() * 3 / 4;
    c.fillEllipse(bg.width() / 4, ground + 10, bg.width() / 3, 18, gfx::hex(0x005f00));
    c.fillEllipse(bg.width() * 3 / 4, ground + 14, bg.width() / 3, 20, gfx::hex(0x008700));
    c.fillRect(gfx::rect(0, ground + 8, bg.width(), bg.height()), gfx::hex(0x005f00));
}

// Like drawSprite, but every visible pixel is blended at `alpha` (0..1):
// a see-through sprite.
void drawSpriteBlended(gfx::Canvas& c, const gfx::Image& sprite, int x, int y, double alpha) {
    for (int sy = 0; sy < sprite.height(); ++sy)
        for (int sx = 0; sx < sprite.width(); ++sx)
            if (sprite.get(sx, sy) != kTransparent) c.pixel(x + sx, y + sy, sprite.get(sx, sy), alpha);
}

struct Mover {
    double x, y, dx, dy;
};

}  // namespace

int main() {
    namespace term = gfx::terminal;
    using Clock = std::chrono::steady_clock;

    // ---- the sprites, drawn as text (12 x 12 ghost, 6 x 6 coin)
    const char* ghostRows[] = {"....WWWW....", "..WWWWWWWW..", ".WWWWWWWWWW.", ".WKKWWWKKWW.", "WWKBWWWKBWWW",
                               "WWKKWWWKKWWW", "WWWWWWWWWWWW", "WWWWWWWWWWWW", "WWWWWWWWWWWW", "WGWWWGWWWGWW",
                               "W.GWG.GWG.GW", "...W...W...W"};
    gfx::Image ghost = spriteFromText(std::vector<std::string>(ghostRows, ghostRows + 12));
    const char* coinRows[] = {"..YY..", ".YOOY.", "YOYYOY", "YOYYOY", ".YOOY.", "..YY.."};
    gfx::Image coin = spriteFromText(std::vector<std::string>(coinRows, coinRows + 6));

    // A white cloud made of ellipses on a transparent (magenta) image.
    gfx::Image cloud(28, 10, kTransparent);
    {
        gfx::Canvas cc(cloud);
        cc.fillEllipse(8, 6, 7, 4, gfx::hex(0xffffff));
        cc.fillEllipse(17, 4, 9, 4, gfx::hex(0xffffff));
        cc.fillEllipse(22, 7, 5, 3, gfx::hex(0xffffff));
    }

    gfx::Options options;
    options.filter = gfx::Filter::Nearest;  // crisp pixel art
    const char* colorterm = std::getenv("COLORTERM");
    if (colorterm && (std::strcmp(colorterm, "truecolor") == 0 || std::strcmp(colorterm, "24bit") == 0))
        options.colorMode = gfx::ColorMode::TrueColor;
    term::Session session;
    gfx::Screen screen(options);
    gfx::Image background, frame;
    std::string out;

    Mover player = {10, 10, 0, 0};
    Mover coins[3] = {{20, 5, 0.9, 0.6}, {40, 20, -0.7, 0.8}, {60, 12, 0.5, -0.9}};
    double cloudX = 0;

    Clock::time_point deadline = Clock::now();
    for (int tick = 0;; ++tick) {
        term::Size size = term::size();
        // New size (or first frame): rebuild the background once.
        if (term::Session::resized() || background.width() != size.columns || background.height() != size.rows * 2) {
            session.write("\x1b[0m\x1b[2J");
            screen.invalidate();
            background.resize(size.columns, size.rows * 2);
            drawBackground(background);
            frame.resize(background.width(), background.height());
        }

        // ---- 1. start from the background (a fast row-by-row copy)
        gfx::Canvas c(frame);
        c.drawImage(background, 0, 0);

        // ---- 2. coins: move, bounce off the edges, draw with transparency
        for (int i = 0; i < 3; ++i) {
            Mover& m = coins[i];
            m.x += m.dx;
            m.y += m.dy;
            if (m.x < 0 || m.x > frame.width() - coin.width()) m.dx = -m.dx;
            if (m.y < 0 || m.y > frame.height() - coin.height()) m.dy = -m.dy;
            c.drawSprite(coin, static_cast<int>(m.x), static_cast<int>(m.y), kTransparent);
        }

        // ---- 3. the ghost, with a soft shadow on the ground under it
        int shadowY = frame.height() * 3 / 4 + 10;
        for (int dx = -5; dx <= 5; ++dx)
            c.pixel(static_cast<int>(player.x) + 6 + dx, shadowY, gfx::hex(0x000000), 0.5);  // blended pixels
        int bob = (tick / 8) % 2;  // a little up-and-down "floating"
        c.drawSprite(ghost, static_cast<int>(player.x), static_cast<int>(player.y) + bob, kTransparent);

        // ---- 4. the cloud in front, 35% opaque, drifting and wrapping
        cloudX += 0.3;
        if (cloudX > frame.width()) cloudX = -cloud.width();
        drawSpriteBlended(c, cloud, static_cast<int>(cloudX), frame.height() / 6, 0.35);

        out.clear();
        screen.draw(frame, out);
        session.write(out);

        // ---- 5. keys until the next frame; arrows move the ghost
        deadline += std::chrono::milliseconds(33);
        if (deadline < Clock::now()) deadline = Clock::now();
        for (;;) {
            int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
            int key = session.readKey(ms > 0 ? ms : 0);
            if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) return 0;
            if (key == term::KeyLeft && player.x > 0) player.x -= 2;
            if (key == term::KeyRight && player.x < frame.width() - ghost.width()) player.x += 2;
            if (key == term::KeyUp && player.y > 0) player.y -= 2;
            if (key == term::KeyDown && player.y < frame.height() - ghost.height() - 1) player.y += 2;
            if (key == term::KeyNone) break;
        }
    }
}
