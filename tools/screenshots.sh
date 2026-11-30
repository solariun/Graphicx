#!/bin/sh
# ============================================================================
#  Graphicx - the examples' screenshots (make screenshots).
#  https://github.com/solariun/Graphicx
# ----------------------------------------------------------------------------
#  Runs every example through bin/gfx-snap (a pseudo-terminal and a small
#  terminal emulator: the picture is what the example really drew) and
#  writes docs/img/examples/<name>.png.
#
#    * interactive examples: a 120 x 36 terminal, the screen after a few
#      seconds (keys or mouse drags are typed first where the example shows
#      nothing until it is used);
#    * examples that print and end: a tall terminal, trimmed to what was
#      printed, at most the first 48 rows;
#    * examples whose result is a PNG file (gfx-chart-image, gfx-png-save,
#      ui-screenshot): that file.
#
#  Examples that write files run in a temporary directory.
# ============================================================================
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SNAP="$ROOT/bin/gfx-snap"
OUT="$ROOT/docs/img/examples"
PICTURE=graphicx-banner-dark.png   # the input of the picture examples, in logos/ (a relative name: no
                                   # home directory in the pictures)
COLS=120
ROWS=36
TALL=200    # rows for the examples that print, before trimming
MAXROWS=48  # the most rows of printed output in a picture
WAIT=3      # seconds before the screenshot

mkdir -p "$OUT"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT INT TERM
cd "$WORK"

# ui NAME [gfx-snap options...]: an interactive example
ui() {
    name=$1
    shift
    "$SNAP" -w "$COLS" -h "$ROWS" -t "$WAIT" "$@" -o "$OUT/$name.png" -- "$ROOT/bin/example-$name"
}

# printed NAME [arguments...]: an example that prints and ends
printed() {
    name=$1
    shift
    "$SNAP" -w "$COLS" -h "$TALL" -t "$WAIT" --trim --max-rows "$MAXROWS" -o "$OUT/$name.png" -- "$ROOT/bin/example-$name" "$@"
}

# file NAME FILE [arguments...]: an example whose result is the PNG FILE
file() {
    name=$1
    result=$2
    shift 2
    "$ROOT/bin/example-$name" "$@" > /dev/null 2>&1
    cp "$result" "$OUT/$name.png"
    echo "$OUT/$name.png: copied from $result"
}

# A sine wave drawn with the mouse (SGR mouse reports: press, drags, release).
sine_drag() {
    awk 'BEGIN {
        s = sprintf("\\e[<0;%d;%dM", 6, 17);
        for (x = 6; x <= 114; x += 1) {
            y = int(17 + 10 * sin((x - 6) / 108 * 6.2832 * 2));
            s = s sprintf("\\e[<32;%d;%dM", x, y);
        }
        printf "%s\\e[<0;114;17m", s;
    }'
}

# ---- interfaces
ui ui-hello
ui ui-form
ui ui-layout
ui ui-dialogs -k 1:m
ui ui-actions-menus
ui ui-controls
ui ui-log-viewer
ui ui-charts
ui ui-dashboard
ui ui-spectrum
(cd "$ROOT/src" && ui ui-file-browser)
ui ui-themes
ui ui-custom-widget -k "1:$(sine_drag)"
ui ui-main-loop -k 1:'\r' -t 4
file ui-screenshot ui-screenshot-report.png
printed ui-testing
ui dashboard

# ---- pictures
printed gfx-hello-picture
printed gfx-shapes
printed gfx-text
printed gfx-colormaps
printed gfx-pixel-modes
(cd "$ROOT/logos" && printed gfx-image-file "$PICTURE" --width 100)
printed gfx-palette
printed gfx-gauge-canvas 23 61 92
file gfx-png-save sunset.png sunset.png
file gfx-chart-image chart.png chart.png
(cd "$ROOT/logos" && printed gfx-picture-panel "$PICTURE")
ui gfx-clock
ui gfx-plasma
ui gfx-starfield
ui gfx-sprite
ui gfx-mandelbrot
ui gfx-life
ui gfx-waterfall
printed hello
(cd "$ROOT/logos" && "$SNAP" -w "$COLS" -h "$ROWS" -t "$WAIT" -o "$OUT/show-image.png" -- "$ROOT/bin/example-show-image" "$PICTURE")
ui animation
TALL=420 printed canvas
