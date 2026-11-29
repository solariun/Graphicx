// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-file-browser.cpp
//
//  What this file does
//  -------------------
//  A small file browser: a TreeView of folders (loaded lazily, when a
//  folder is opened), a sortable Table of the selected folder's files
//  (name, size, modified) and a KeyValue with the details of the selected
//  file.  Nothing is ever changed on disk.
//
//      ./bin/example-ui-file-browser [folder]      (default: the current one)
//
//  Keys: Tab moves between the tree and the table.  Tree: ↑/↓ move, → opens
//  a folder, ← closes it.  Table: ↑/↓ move, click a header (or < / >) to
//  sort by that column, click it again (or /) to reverse.  r reloads,
//  q / Esc / Ctrl+C quit.
//
//  How it fits in
//  --------------
//  TreeView, TreeNode and KeyValue are in controls.h, Table in widgets.h.
//  The size column sorts by real size ("900 B" < "2.1 KB" < "1.0 MB") with
//  its own Column::less; the date column sorts as text (ISO dates sort
//  that way).  Directory reading uses POSIX (dirent.h, sys/stat.h).
// ============================================================================
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

// ---------------------------------------------------------------- helpers --

struct Entry {
    std::string name;
    bool folder;
    double size;
    std::time_t modified;
};

// The entries of a folder (no "." and ".."), folders first, by name.
static std::vector<Entry> listFolder(const std::string& path) {
    std::vector<Entry> out;
    DIR* d = opendir(path.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        struct stat st;
        if (stat((path + "/" + name).c_str(), &st) != 0) continue;
        Entry en = {name, S_ISDIR(st.st_mode), static_cast<double>(st.st_size), st.st_mtime};
        out.push_back(en);
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        return a.folder != b.folder ? a.folder : a.name < b.name;
    });
    return out;
}

// 1536 -> "1.5 KB".
static std::string humanSize(double bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (bytes >= 1024 && u < 4) {
        bytes /= 1024;
        ++u;
    }
    char b[32];
    std::snprintf(b, sizeof(b), u == 0 ? "%.0f %s" : "%.1f %s", bytes, units[u]);
    return b;
}

// "1.5 KB" -> 1536 (the inverse of humanSize, for sorting the column).
static double parseSize(const std::string& s) {
    double v = std::atof(s.c_str());
    if (s.find("KB") != std::string::npos) v *= 1024.0;
    if (s.find("MB") != std::string::npos) v *= 1024.0 * 1024;
    if (s.find("GB") != std::string::npos) v *= 1024.0 * 1024 * 1024;
    if (s.find("TB") != std::string::npos) v *= 1024.0 * 1024 * 1024 * 1024;
    return v;
}

static std::string isoTime(std::time_t t) {
    char b[32];
    std::strftime(b, sizeof(b), "%Y-%m-%d %H:%M", std::localtime(&t));
    return b;
}

// Folder nodes get one placeholder child, so the tree shows a ▸ to open
// them; the real children are loaded when the node is first expanded.
static const char* kPlaceholder = "(loading)";

static void addFolders(TreeNode& node, const std::string& path) {
    node.clear();
    std::vector<Entry> entries = listFolder(path);
    for (size_t i = 0; i < entries.size(); ++i) {
        if (!entries[i].folder) continue;
        std::string child = path + "/" + entries[i].name;
        node.add(entries[i].name, 0, child).leaf(kPlaceholder);  // key = the full path
    }
}

// ------------------------------------------------------------------- main --

int main(int argc, char** argv) {
    std::string rootPath = argc > 1 ? argv[1] : ".";
    App app(gfx::theme("orange"));

    TreeView tree;
    tree.setBorder(true, "Folders");
    Table files;
    files.title = "Files";
    files.addColumn("Name");                      // a share of the free width
    files.addColumn("Size", 10, gfx::Align::Right);
    files.addColumn("Modified", 16);
    files.columns[1].less = [](const std::string& a, const std::string& b) { return parseSize(a) < parseSize(b); };
    files.columns[2].less = [](const std::string& a, const std::string& b) { return a < b; };
    files.sortBy(0);  // keep the rows sorted by name until the user picks a column
    KeyValue details;
    details.setBorder(true, "Details");
    StatusBar status;

    std::string currentFolder;

    // Fill the table from a folder.
    auto showFolder = [&](const std::string& path) {
        currentFolder = path;
        files.rows.clear();
        std::vector<Entry> entries = listFolder(path);
        for (size_t i = 0; i < entries.size(); ++i) {
            const Entry& e = entries[i];
            std::vector<std::string> row;
            row.push_back(e.folder ? e.name + "/" : e.name);
            row.push_back(e.folder ? "" : humanSize(e.size));
            row.push_back(isoTime(e.modified));
            files.rows.push_back(row);
        }
        files.selected = files.rows.empty() ? -1 : 0;
        files.title = "Files in " + path;
        if (files.onSelect && files.selected >= 0) files.onSelect(files.selected);
    };

    // Details of the selected row.
    files.onSelect = [&](int row) {
        details.clear();
        if (row < 0 || row >= static_cast<int>(files.rows.size())) return;
        const std::vector<std::string>& r = files.rows[static_cast<size_t>(row)];
        std::string path = currentFolder + "/" + r[0];
        details.heading("File").add("Name", r[0]).add("Folder", currentFolder);
        struct stat st;
        if (stat(path.c_str(), &st) == 0) {
            details.add("Type", S_ISDIR(st.st_mode) ? "folder" : "file", S_ISDIR(st.st_mode) ? Tone::Good : Tone::Normal);
            details.add("Size", humanSize(static_cast<double>(st.st_size)) + " (" +
                                    std::to_string(static_cast<long long>(st.st_size)) + " bytes)");
            details.add("Modified", isoTime(st.st_mtime));
            char mode[8];
            std::snprintf(mode, sizeof(mode), "%03o", static_cast<unsigned>(st.st_mode & 0777));
            details.add("Mode", mode, (st.st_mode & 0002) ? Tone::Warn : Tone::Normal);
        }
    };
    files.onSort = [&](int column, bool ascending) {
        app.notify("sorted by " + files.columns[static_cast<size_t>(column)].title + (ascending ? " ▲" : " ▼"), 2);
    };
    // Enter on a folder row opens it in the tree.
    files.onActivate = [&](int row) {
        std::string name = files.rows[static_cast<size_t>(row)][0];
        if (name.empty() || name[name.size() - 1] != '/') return;
        TreeNode* here = tree.selectedNode();
        if (!here) return;
        if (!here->expanded) tree.setExpanded(*here, true);
        TreeNode* child = here->find(currentFolder + "/" + name.substr(0, name.size() - 1));
        if (child) tree.select(child);
    };

    // The tree: lazy loading on the first expand, the table follows the selection.
    tree.onToggle = [&](TreeNode& node) {
        if (node.expanded && node.count() == 1 && node.child(0).label == kPlaceholder) addFolders(node, node.key);
    };
    tree.onSelect = [&](TreeNode& node) { showFolder(node.key); };

    auto reload = [&]() {
        tree.root.clear();
        TreeNode& top = tree.root.add(rootPath, 0, rootPath);
        addFolders(top, rootPath);
        top.setExpanded();
        tree.select(&top);  // onSelect fills the table
    };
    reload();

    app.actions().add("reload", "Reload", [&]() {
        reload();
        app.notify("reloaded", 2, Tone::Good);
    }).key('r');
    app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q').key(gfx::terminal::KeyEscape);

    // Wide screens: three panes; narrow ones: the details go under the table.
    Layout right = column().add(files, flex()).add(details, fixed(9));
    app.setLayout(column()
                      .add(responsive()
                               .when(120, row().gap(1).add(tree, fixed(30)).add(files, flex()).add(details, fixed(40)))
                               .otherwise(row().gap(1).add(tree, fixed(26)).add(right, flex())),
                           flex())
                      .add(status, fixed(1)));
    app.focus(tree);

    app.run(30, [&]() {
        status.clear();
        status.addRight(std::to_string(files.rows.size()) + " entries   Tab switch  click headers to sort  r reload  q quit");
    });
    return 0;
}
