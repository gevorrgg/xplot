# Architecture

The code is split into four layers. Each one depends only on the layers below it:

```
        app        window, main loop, event handling
       ╱   ╲
     ui     │      ImGui panel: formula input, examples, help
       ╲   ╱
       plot        graphs, camera, grid, SFML renderer        (library gc_plot)
         │
       math        parsing and pretty-printing (muparser)     (library gc_math)
```

`gc_math` and `gc_plot` are static libraries with no ImGui dependency, which makes
them easy to test: the tests link only against them.

## math — formulas

| File | Responsibility |
|------|----------------|
| `Tokenizer`  | Lexer: splits text into numbers, names, operators and parentheses. Evaluates nothing. |
| `Expression` | Wrapper around muparser. `Expression::compile(text)` returns `std::expected<Expression, std::string>`: either a function or a readable error message. |
| `Formatter`  | `toPrettyMath(text)` turns `x^2 - 2*x` into `𝑥² − 2𝑥` using Unicode characters. |

**Why muparser plus a lexer of our own.** muparser does all the parsing and
evaluation. The lexer only handles two things muparser cannot:

1. **Implicit multiplication.** `toParserSyntax("2x(x+1)")` inserts the asterisks
   (`2*x*(x+1)`) before the text reaches the parser. A name followed by `(` is a
   function call unless it is `x`, `pi`, `e` or `tau`.
2. **Pretty-printing.** The formatter walks the tokens and picks glyphs:
   variables become math italic (U+1D44E…), simple powers become superscripts,
   `sqrt` becomes `√`, `abs(…)` becomes `|…|`, binary minus becomes a spaced `−`.
   If an exponent cannot be written with superscripts (`2^(x/2)`), it is printed
   as typed — formatting never "breaks" the input.

**Parser lifetime.** muparser keeps a pointer to the variable `x`. The parser state
therefore lives on the heap (`Expression::Impl`), and `Expression` is move-only:
moving it never changes the address of `x`.

## plot — model and rendering

| File | Responsibility |
|------|----------------|
| `Graph`        | One function: source text, compiled expression, error, color, visibility. `setSource()` recompiles immediately. |
| `GraphList`    | Ordered list of graphs; hands out unique `GraphId`s and the next palette color. |
| `Palette`      | Curve and canvas colors. |
| `Viewport`     | The camera: centre in world coordinates plus scale (pixels per unit). Converts world ↔ screen, pans, zooms smoothly around the cursor. |
| `GridSpacing`  | Chooses the grid step (1–2–5 × 10ⁿ) and formats axis labels. |
| `CurveSampler` | Evaluates the function at every horizontal pixel and splits the curve where it is undefined or crosses an asymptote. |
| `Polyline`     | Builds triangles for a thick line with clean joins. |
| `Picking`      | Finds the curve point near the cursor (for the coordinate readout). |
| `PlotRenderer` | Draws a frame: minor grid → major grid → axes → labels → curves → highlighted point. |

**Coordinate systems.** World Y points up, screen Y points down. All conversions
live in `Viewport`; the rest of the code only uses them. World coordinates are
`double` so that deep zoom keeps its precision.

**Exponential zoom.** Every input (wheel notch, pinch step, key, button) is
turned into an exponent in `plot/Zoom.hpp`, and the scale is multiplied by
e^exponent. Equal inputs therefore always change the scale by the same ratio,
at any zoom level, and zooming in and back out returns exactly to the start.

**High-DPI / 4K rendering.** Everything is drawn in physical pixels.
`app/DisplayScale` reports the display's pixels per logical point (2 on Retina
and 4K, 1.5 at 150 % on Windows; override with `GC_UI_SCALE`), and that factor
is passed to the fonts (rasterised at full size), the ImGui theme
(`ScaleAllSizes`), the sidebar, the plot renderer (line widths, labels) and the
viewport (default scale), so the window looks the same size on any screen but
uses every pixel. On macOS SFML 3 supports this but switches it off at window
creation; `cmake/patches/SfmlMacHighDpi.cmake` turns it on when SFML is fetched.

**Trackpad pinch.** SFML does not report pinch gestures, so on macOS
`app/PinchGesture_macos.mm` installs an `NSEvent` local monitor for magnify
events and hands them to `Application`, which applies them with
`Viewport::zoomImmediately()` — without animation, so the plot follows the
fingers. Other platforms use a no-op stub (`PinchGesture_stub.cpp`).

**Smooth zoom.** The mouse wheel changes the *target* scale, and
`Viewport::update(dt)` moves the current scale towards it exponentially in log
space every frame. This is independent of the frame rate, and the point under the
cursor stays put.

**Asymptotes.** If the value jumps from above the canvas to below it (or back)
between two neighbouring pixels, it is treated as a discontinuity and the line is
not connected. That is why `tan(x)` and `1/x` have no false vertical lines.

## ui — interface

| File | Responsibility |
|------|----------------|
| `ImGuiSession` | RAII: initialises and shuts down ImGui-SFML. |
| `Fonts`        | Loads Inter (UI) and STIX Two Math (formulas) into the ImGui atlas. |
| `Theme`        | Light theme: rounding, padding, colors. |
| `Sidebar`      | Left panel: function cards, add button, examples, help, footer. |
| `HoverLabel`   | The coordinate bubble next to the highlighted point. |

**Fonts and Unicode.** Math italic letters live outside Unicode's Basic
Multilingual Plane (U+1D400+), so ImGui is compiled with `IMGUI_USE_WCHAR32`
(see `cmake/Dependencies.cmake`).

**Changing the list while drawing it.** Graphs cannot be added or removed while
the panel iterates over them — that would invalidate references. User actions are
collected in `PendingEdits` and applied after the loop.

## app — application

`Application` owns the window, the ImGui session, fonts, the sidebar, the renderer,
the graph list and the camera. Member order matters: ImGui is created after the
window and destroyed before it.

One frame:

1. `processEvents()` — events go to ImGui and, when the event is over the plot
   and no popup is open, to the camera: drag, wheel/pinch zoom, `Home`, `+`/`−`.
2. `ImGui::SFML::Update()` and `Viewport::update(dt)`.
3. Find the curve point under the cursor.
4. Build the UI (`Sidebar::draw`, `drawHoverLabel`).
5. Render the plot with SFML, then the ImGui interface on top.

### Desktop integration

- `Assets` finds the fonts relative to the executable: `../Resources/assets`
  (macOS bundle), `assets/` next to it (Windows, build tree),
  `../share/graphing-calculator/assets` (Linux install), then the working
  directory and the source tree.
- `main.cpp` reports startup failures with `showFatalError` — a native dialog
  (`NSAlert` on macOS, `MessageBox` on Windows, stderr on Linux), since a
  desktop app has no visible console.
- `src/CMakeLists.txt` turns the executable into an `.app` bundle on macOS
  (Info.plist, icon, assets, ad-hoc signature) and a GUI-subsystem `.exe` with
  an icon and version resource on Windows. It writes the executable's path to
  `build/app-path.txt` for `run.sh`.
- `cmake/Packaging.cmake` holds the install layout per platform and the CPack
  installers: DMG (macOS); NSIS installer + ZIP with the MSVC runtime
  app-local (Windows); DEB, RPM and a self-extracting `.run` (Linux).
- The `.run` installer is built by CPack's External generator:
  `packaging/linux/MakeRunInstaller.cmake` appends a `tar.gz` of the staged
  install tree to `packaging/linux/installer.sh.in`, a POSIX shell script that
  extracts it into the prefix, records the installed files and installs an
  uninstaller.
- `package.sh` (macOS/Linux) and `package.ps1` (Windows, via winget) install
  the toolchain and run CPack.

## Tests

`tests/` contains GoogleTest suites for every non-UI module. Each `TEST` is
registered with CTest through `gtest_discover_tests`, so `ctest` lists and runs
them individually.

## How to add…

- **A new function** — `registerExtensions()` in `math/Expression.cpp`, optionally
  a glyph in `functionGlyph()` in `math/Formatter.cpp`, and a line in the help
  table `kSyntax` in `ui/Sidebar.cpp`.
- **A new constant** — the same places plus `isValueName()` in
  `math/Tokenizer.cpp`, so implicit multiplication (`2c`) works.
- **A palette color** — `kGraphColors` in `plot/Palette.hpp`.
