// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/tui.h
//
//  What this file does
//  -------------------
//  One include for the whole interface toolkit, for programs that do not
//  want to know which header holds what:
//
//      #include <graphicx/tui.h>
//      int main() {
//          gfx::ui::App app;
//          gfx::ui::Button quit("Quit");
//          quit.onPress = [&]() { app.quit(); };
//          app.setLayout(gfx::ui::column().add(quit, gfx::ui::fit()));
//          app.run();
//      }
//
//  How it fits in
//  --------------
//  Includes every interface header (widgets, layouts, actions, dialogs,
//  views, rich text, controls, forms, charts, exports, testing) and the
//  picture headers they build on.  Large programs may include only the
//  headers they use, to compile a little faster.
//
//  Contributing
//  ------------
//  A new public header of the interface layer is added here too.
// ============================================================================
#ifndef GRAPHICX_TUI_H
#define GRAPHICX_TUI_H

#include "canvas.h"
#include "color.h"
#include "graphicx.h"
#include "png.h"
#include "terminal.h"
#include "ui.h"
#include "widgets.h"

#include "actions.h"
#include "charts.h"
#include "controls.h"
#include "dialogs.h"
#include "export.h"
#include "form.h"
#include "layout.h"
#include "maps.h"
#include "richtext.h"
#include "testing.h"
#include "views.h"

#endif
