# Notepadd

A lightweight, Notepad++-style tabbed text and code editor written in C++17 with raylib and Dear ImGui. All application source files in `src/` are written without comments.

![Notepadd](https://img.shields.io/badge/C%2B%2B-17-blue) ![UI](https://img.shields.io/badge/UI-raylib%20%2B%20Dear%20ImGui-informational)

## Features

- Multi-tab editing with reorderable tabs, unsaved-change markers, a new-tab button, and save prompts when closing
- Built-in file browser for Open and Save As, with folder navigation, file sizes, timestamps, filename entry, and overwrite confirmation
- Recent files list, command-line file arguments, and drag-and-drop file opening
- Session restore: open tabs, active tab, and cursor positions are saved on exit and reopened on the next launch (passing file arguments opens those files instead of restoring the previous session)
- Syntax highlighting for 20 languages with automatic detection by file extension
- Undo / redo, cut / copy / paste, select all, auto-indent for code languages
- Word wrap toggle with word-aware wrapping, wrapped-row mouse mapping, and wrapped cursor navigation
- Preferences dialog (Ctrl+,): theme (Dark / Light / System auto), editor font size, tab size (2/4/8), spaces instead of tabs, word wrap, line numbers, whitespace, auto-close brackets/quotes, matching-bracket highlight, auto-save enable and interval
- Auto-save for modified files on disk plus periodic crash-recovery backups for unsaved, untitled, and dirty buffers; backups are restored as dirty tabs after a crash
- External change detection: tabs mark files modified by another program, and File > Reload from Disk reloads them (with confirmation if the tab has unsaved edits)
- Find and Replace bar with match case, whole word, wrap around, regular expressions (including `$1` capture replacement), Replace, and Replace All
- Find in Files dialog (Ctrl+Shift+F): recursive folder search with filters (`*.cpp;*.h`), regex / whole word / case options, clickable results, and Replace All in Files
- Go To Line dialog
- Editing helpers: toggle line comment (Ctrl+/), duplicate line or selection (Ctrl+D), move line or selection up/down (Alt+Up / Alt+Down)
- Multi-cursor editing: add cursors above/below (Ctrl+Alt+Up / Ctrl+Alt+Down), type / Enter / Backspace / Delete across all cursors, Escape or click to clear
- Split view: two side-by-side editable panes with independent file selectors and focus tracking
- Export as HTML (syntax-colored) and Export as PDF, plus Print via CUPS `lp` (Ctrl+P)
- Status bar showing cursor position, language, encoding, line endings, modified state, and zoom
- Zoom with keyboard, toolbar buttons, or Ctrl + mouse wheel
- Toggle visible whitespace and line numbers from toolbar, menu, or Preferences
- Dark and light themes, switched instantly from the toolbar or View > Theme, plus a System (auto) option that follows the OS color scheme
- Fullscreen mode
- Encodings: UTF-8, UTF-8 with BOM, UTF-16 LE, UTF-16 BE, ISO-8859-1 auto-detection, decoding, conversion from Edit > Encoding, and encoding on save; LF / CRLF detection and EOL conversion; binary file rejection
- Session settings (theme, zoom, font size, tab size, spaces, word wrap, line numbers, auto-save, recent files, open tabs, cursor positions) persisted to `~/.config/notepadd/config.ini`

## Syntax Highlighting

Plain Text, C, C++, C#, Java, Python, JavaScript, TypeScript, JSON, HTML / XML, CSS, Markdown, SQL, Lua, Shell Script, Rust, Go, GLSL, HLSL, AngelScript.

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl+N | New file |
| Ctrl+O | Open file |
| Ctrl+S | Save |
| Ctrl+Shift+S | Save as |
| Ctrl+W | Close tab |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+X / Ctrl+C / Ctrl+V | Cut / Copy / Paste |
| Ctrl+A | Select all |
| Ctrl+F | Find |
| Ctrl+H | Replace |
| Ctrl+Shift+F | Find in Files |
| F3 / Shift+F3 | Find next / previous |
| Ctrl+G | Go to line |
| Ctrl+/ | Toggle comment |
| Ctrl+D | Duplicate line / selection |
| Alt+Up / Alt+Down | Move line up / down |
| Ctrl+Alt+Up / Ctrl+Alt+Down | Add cursor above / below |
| Ctrl+, | Preferences |
| Ctrl+P | Print |
| Escape | Close find bar / clear extra cursors / clear selection |
| Ctrl+PageDown / Ctrl+Tab | Next tab |
| Ctrl+PageUp / Ctrl+Shift+Tab | Previous tab |
| Ctrl+= / Ctrl+- / Ctrl+0 | Zoom in / out / reset |
| Ctrl+Mouse wheel | Zoom editor |
| F11 | Toggle fullscreen |

## Building

Requirements: CMake 3.16+, a C++17 compiler, and raylib. On Linux you also need GLFW, X11, and OpenGL development packages. If raylib is not installed, CMake fetches raylib 5.5 automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run:

```bash
./build/notepadd
./build/notepadd path/to/file.cpp [more_files...]
```

## Project Layout

```text
CMakeLists.txt
src/
  main.cpp          window, raylib + rlImGui setup, fonts, main loop
  app.h / app.cpp   application state, menus, toolbar, tabs, find/replace, find in files, preferences, split view, export, modals
  document.h/.cpp   document model and text file read/write
  file_dialog.h/.cpp built-in ImGui file browser
  languages.h/.cpp  language registry and definitions
  theme.h/.cpp      dark/light ImGui style and editor palettes
  paths.h/.cpp      path, string, and size utilities
  fonts.h           loaded UI and monospace font handles
third_party/
  imgui/            Dear ImGui 1.93.2 WIP
  rlImGui/          rlImGui raylib backend (with Font Awesome icons)
  text_editor/      ImGuiColorTextEdit based text editor widget
```

## Third-Party Libraries

- raylib (zlib license)
- Dear ImGui (MIT license)
- rlImGui (zlib license)
- ImGuiColorTextEdit (MIT license) with local adjustments for exact text round-tripping, selection replacement, wrapped rendering, auto-close/matching brackets, spaces-for-tabs, line number toggle, multi-cursor input/rendering, and HTML export
