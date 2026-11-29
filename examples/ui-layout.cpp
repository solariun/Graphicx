// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-layout.cpp
//
//  What this file does
//  -------------------
//  A tour of layout.h: every container in one screen, with no rectangle
//  arithmetic anywhere.  RESIZE THE WINDOW to watch it adapt:
//
//    * column() / row()  the page skeleton: header, body, status line;
//    * fixed / percent / flex / fit sizes, gap() and padding();
//    * framed(panel, ...) a titled frame around content;
//    * stack()           pages: only one shown, chosen by the tabs;
//    * grid(n)           equal cells, row by row;
//    * responsive()      a sidebar beside the pages on a wide screen,
//                        which disappears below 90 columns;
//    * showIf()          the help box collapses when you press h.
//
//      ./bin/example-ui-layout
//
//  Keys: ←/→ (or a click) on the tabs switch pages, h shows / hides the
//  help, q / Esc / Ctrl+C quit.
//
//  How it fits in
//  --------------
//  app.setLayout(tree) keeps the tree and applies it to the screen before
//  every frame, so sizes follow the window and hidden parts collapse.
// ============================================================================
#include <string>

#include <graphicx/tui.h>

using namespace gfx::ui;

int main() {
    App app(gfx::theme("blue"));

    // ---- header: a title on the left, tabs on the right.
    Label title(" Layout tour", gfx::Align::Left);
    title.setAttrs(Bold);
    Tabs tabs;
    tabs.tabs = {"Grid", "Text", "Sizes"};

    // ---- sidebar (only on wide screens): a list in a frame.
    Panel sideFrame("Sidebar");
    ListBox side;
    side.setItems({"Inbox", "Drafts", "Sent", "Archive", "Trash"});
    side.selected = 0;

    // ---- page 1: a grid of 3 columns, each cell a small framed label.
    Panel cellFrames[6];
    Label cellText[6];
    Layout cells = grid(3).gap(1);
    for (int i = 0; i < 6; ++i) {
        cellFrames[i].setTitle("Cell " + std::to_string(i + 1));
        cellText[i].setText("grid(3) cell").setAlign(gfx::Align::Center);
        cells.add(framed(cellFrames[i], column().add(spacer()).add(cellText[i], fixed(1)).add(spacer())));
    }

    // ---- page 2: wrapped text in a frame with padding.
    Panel textFrame("Wrapped text");
    Label text;
    text.setWrap().setText(
        "A Label with setWrap() breaks its text at word boundaries to fit the width it is given. "
        "Make the window narrower and wider: the layout gives this label a new width every frame "
        "and the text flows again. framed(panel, content) puts the panel on the outside and the "
        "content inside its border; padding(1, 2, 1, 2) leaves a margin (top, right, bottom, left).");
    Layout textPage = framed(textFrame, Layout(text).padding(1, 2, 1, 2));

    // ---- page 3: the four kinds of size side by side.
    Panel fixedBox("fixed(16)"), percentBox("percent(25)"), flexBox("flex()"), fitBox("fit()");
    Label fixedText("16 columns"), percentText("1/4 of the row"), flexText("what is left"), fitText("as wide as me");
    Layout sizes = row()
                       .gap(1)
                       .add(framed(fixedBox, Layout(fixedText).padding(1)), fixed(16))
                       .add(framed(percentBox, Layout(percentText).padding(1)), percent(25))
                       .add(framed(flexBox, Layout(flexText).padding(1)), flex())
                       // fit() asks the node for its preferred size: the label plus the frame.
                       .add(framed(fitBox, Layout(fitText).padding(1)), fit());

    // stack(): all three pages in one place, page() picks the one shown.
    Layout pages = stack().add(cells).add(textPage).add(sizes).page([&]() { return tabs.selected; });

    // ---- help box at the bottom, collapsible with showIf().
    bool showHelp = true;
    Panel helpFrame("Help");
    RichLabel help("[accent]←/→[/] switch tabs   [accent]h[/] hide this box   [accent]q[/] quit   "
                   "[dim]resize the window: below 90 columns the sidebar goes away[/]");
    help.setWrap();

    StatusBar status;

    // ---- responsive(): the body with a sidebar when there is room.
    Layout body = responsive()
                      .when(90, row().gap(1).add(framed(sideFrame, side), fixed(20)).add(pages, flex()))
                      .otherwise(pages);

    app.setLayout(column()
                      .add(row().add(title, flex()).add(tabs, fit()), fixed(1))
                      .add(body, flex())
                      .add(framed(helpFrame, Layout(help).padding(0, 1, 0, 1)).showIf([&]() { return showHelp; }), fixed(4))
                      .add(status, fixed(1))
                      .padding(0, 1, 0, 1));
    app.focus(tabs);

    app.bindKey('h', [&]() { showHelp = !showHelp; });
    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });

    // Show the screen size in the status bar (run's tick: before every frame).
    app.run(30, [&]() {
        gfx::Rect s = app.screen();
        status.clear();
        status.addRight(std::to_string(s.width) + " x " + std::to_string(s.height) +
                        (s.width >= 90 ? "  (wide: sidebar)" : "  (narrow: no sidebar)"));
    });
    return 0;
}
