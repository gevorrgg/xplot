# XPlot

An interactive function plotter written in C++23. Type functions on the keyboard,
see them typeset in a proper math font, and plot as many as you like — each in its
own color.

![XPlot on macOS: several graphs with their intersections marked](docs/screenshots/overview.png)

| ![The plane drawn in a custom basis î, ĵ](docs/screenshots/basis.png) | ![The sidebar hidden with Cmd+B](docs/screenshots/focus.png) |
|:---:|:---:|
| Any basis: the grid and the graphs follow î and ĵ | The sidebar hidden with `Cmd+B` |

## Features

- **Keyboard input** with instant plotting.
- **Typeset formulas** in STIX Two Math: `x^2 - 2*x` → 𝑥² − 2𝑥,
  `sqrt(abs(x))` → √|𝑥|, `x <= 1` → 𝑥 ≤ 1.
- **Multiple graphs** at once, each with its own palette color.
  Click the eye to hide or show a graph, click the color dot to change its color.
- **Parameters with sliders**: any other letter is a parameter — type
  `a sin(bx) + c` and sliders for 𝑎, 𝑏 and 𝑐 appear. Drag them, type a value,
  the bounds or a step (the slider then moves by whole steps), or press ▶ to
  sweep a parameter back and forth.
- **Parametric curves**: `(cos(3t), sin(2t))` draws the curve traced by
  (𝑥(𝑡), 𝑦(𝑡)) for 𝑡 from 0 to 2π, or any range you type under it.
- **Implicit curves**: an equation in x and y — `x^2 + y^2 = 4`,
  `y^2 = x^3 - x`, `sin(x) = cos(y)` — draws every point where both sides are
  equal, closed loops and separate branches included. `y = …` without y on the
  right stays an ordinary function.
- **Clear error messages**: "Missing closing parenthesis", "Unknown name 'foo'".
- **Exponential zoom** around the cursor — mouse wheel, trackpad pinch, keys or
  buttons — and drag to pan. On a macOS trackpad, spreading the fingers
  sideways zooms only X, up and down only Y, diagonally both; the grid adapts
  to each axis.
- **Intersections** of the graphs are marked with rings, and so are the points
  where a function crosses the axes — its zeros and its value at 0 — in the
  function's color; hover one to read its coordinates.
- **Coordinate readout** when hovering over a curve.
- **Multithreaded**: curves and intersections are computed on all CPU cores and
  cached, so a still frame costs nothing.
- **Smart grid**: 1–2–5 × 10ⁿ steps, labels with just enough precision,
  scientific notation (`2·10⁶`) at extreme zoom levels.
- **Native look on macOS**: the sidebar floats as a rounded island with the
  plot showing through; on Windows and Linux it is docked to the window edge.
  It slides away with `Cmd+B` / `Ctrl+B` and scrolls smoothly.
- **Native-resolution rendering** on Retina and 4K screens: the plot, text and
  formulas are drawn pixel-for-pixel, not upscaled. Set `GC_UI_SCALE=2` to
  scale the interface on Linux 4K displays, where the scale cannot be detected.
- **Correct discontinuities**: `tan(x)`, `1/x`, `sqrt(x)` draw no false vertical lines.
- **Any basis (î, ĵ)**: type the components of î and ĵ, or tick "Show î and ĵ
  on the plot" and drag the green î and red ĵ arrows, and the grid, the axes and every graph are rebuilt in the new
  coordinates — y = f(x) is drawn at x·î + f(x)·ĵ. Presets (rotation, shear,
  60° lattice, stretch, swapped axes) animate smoothly; "Swap x ↔ y" exchanges
  the current î and ĵ, so a second click turns the plane back. The determinant
  shows how areas and orientation change.

## Quick start

The scripts in `scripts/` and `packaging/` install **everything** the project
needs — even on a machine with nothing installed — then build and run:

```bash
./scripts/run.sh             # install dependencies, build, start the app
./scripts/test.sh            # install dependencies, build, run the GoogleTest suite
./scripts/test.sh -R Formatter   # extra arguments go to ctest
./scripts/docs.sh            # install Doxygen, generate the documentation (--open to view it)
./packaging/package.sh       # install dependencies, build, create the installers (see below)
```

They work on macOS and on Linux with `apt` (Debian/Ubuntu), `dnf` (Fedora),
`pacman` (Arch) or `zypper` (openSUSE). What they do:

1. **Compiler** — on macOS, opens the installer for the Xcode Command Line Tools
   (then re-run the script); on Linux, installs GCC and `make`, and a newer GCC
   if the default one lacks C++23 support.
2. **System libraries** (Linux) — X11, XRandR, Xcursor, Xi, udev and OpenGL
   headers needed by SFML, and `git`, which SFML uses to download FreeType.
3. **CMake** — uses the installed one if it is 3.28 or newer, otherwise downloads
   the official binaries into `.tools/` (no root needed).
4. **C++ libraries** — SFML, ImGui, ImGui-SFML, muparser and GoogleTest are
   downloaded by CMake during configuration.

Only already-missing packages are installed, so later runs just rebuild what
changed. `sudo` is used for system packages only. Environment overrides:
`BUILD_DIR`, `BUILD_TYPE`, `CXX`/`CC`.

## Building manually

You only need **CMake ≥ 3.28** and a **C++23** compiler (Clang 17+, GCC 13+,
MSVC 19.36+). All libraries are downloaded automatically on the first configure.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The first build takes a couple of minutes because SFML and FreeType are compiled.

On Linux, SFML needs a few system packages (Ubuntu example):

```bash
sudo apt install libxrandr-dev libxcursor-dev libxi-dev libudev-dev \
                 libgl1-mesa-dev
```

### Running

The build produces a native desktop application:

| Platform | Result                                                         |
|----------|----------------------------------------------------------------|
| macOS    | `build/src/XPlot.app` — double-click it in Finder |
| Windows  | `build\src\XPlot.exe` — no console window         |
| Linux    | `build/src/xplot`                                 |

```bash
open "build/src/XPlot.app"   # macOS
./build/src/xplot             # Linux
```

The fonts (`assets/`) are copied into the bundle on macOS and next to the
executable elsewhere, so the app runs from anywhere.

## Desktop app and installers

One command builds the app and its installers into `build/packages/`. Like
`scripts/run.sh`, it first installs everything that is missing.

| Platform | Command                    | Result                                             |
|----------|----------------------------|----------------------------------------------------|
| macOS    | `./packaging/package.sh`   | `XPlot-2.2.0-macOS.dmg`                            |
| Windows  | `packaging\package.bat` (double-click) or `.\packaging\package.ps1` | `XPlot-2.2.0-Windows.exe` (installer), `…-Windows.zip` (portable) |
| Linux    | `./packaging/package.sh`   | `xplot-2.2.0-linux-<arch>.run` (any distribution), `.deb`, and `.rpm` on Fedora/openSUSE |

With the tools already installed, `cmake --build build --target package` does the same.

**macOS** — open the `.dmg` and drag the app to Applications. The app is signed
ad hoc, not notarized: the first time you open a downloaded copy, right-click it
and choose **Open** (or run
`xattr -dr com.apple.quarantine "/Applications/XPlot.app"`).
Requires macOS 13.3 or newer.

**Windows** — `packaging\package.bat` installs Visual Studio Build Tools (C++), CMake and
[NSIS](https://nsis.sourceforge.io) with `winget` if they are missing. The
installer it produces puts the app in Program Files, adds Start-menu and desktop
shortcuts, registers an uninstaller under *Settings → Apps*, offers to start the
app when it finishes, and replaces an older version when you upgrade. It includes
the Visual C++ runtime, so the target PC needs nothing else. Windows 10 or newer.

**Linux** — the `.run` installer works on any distribution:

```bash
sh xplot-2.2.0-linux-x86_64.run        # for you, into ~/.local (no root)
sudo sh xplot-2.2.0-linux-x86_64.run   # for all users, into /usr/local
sh xplot-2.2.0-linux-x86_64.run --help # --prefix DIR, --uninstall, --yes
```

It adds a menu entry and icons, checks that the system's X11/OpenGL libraries
are present, and leaves an uninstaller at
`<prefix>/share/xplot/uninstall.sh`. The `.deb`/`.rpm` install into
`/usr` through the package manager (`sudo apt install ./xplot_*.deb`,
`sudo dnf install ./xplot-*.rpm`), which also pulls in the libraries.
The C++ runtime is linked into the binary, so it runs on distributions with an
older compiler than the build machine. It does need a glibc at least as new as
the build machine's, so build on the oldest distribution you want to support
(the `.run` installer checks this and installs nothing on a system that is too old).

### Builds on GitHub

No Windows PC (or Mac, or Linux box)? `.github/workflows/build.yml` builds all
installers on GitHub's machines on every push: open **Actions → the latest run →
Artifacts** and download `windows`, `macos` or `linux`. Pushing a tag such as
`v2.2.0` also publishes them as a GitHub Release. The macOS app there is
universal (Apple Silicon and Intel); the Linux packages are built on Ubuntu
22.04, so they run on that and newer distributions.

All third-party libraries are linked statically, so a package contains only the
app, its fonts and the icon. Packaging files live in `packaging/` (regenerate the
icons with `python3 packaging/make_icons.py`) and `cmake/Packaging.cmake`.

### Tests

The unit tests use [GoogleTest](https://github.com/google/googletest):

```bash
ctest --test-dir build --output-on-failure
# or run the binary directly, e.g. with a filter:
./build/tests/gc_tests --gtest_filter='Formatter.*'
```

### Documentation

`./scripts/docs.sh` generates one HTML site with this README, the
[architecture notes](docs/ARCHITECTURE.md) and the API reference from the
Doxygen comments in `src/`. It installs [Doxygen](https://www.doxygen.nl) if it
is missing (through Homebrew on macOS) and uses Graphviz for diagrams when it
is installed:

```bash
./scripts/docs.sh --open          # → build/docs/html/index.html
# or, with Doxygen already installed:
cmake --build build --target docs
```

### CMake options

| Option                  | Default | Purpose                              |
|-------------------------|---------|--------------------------------------|
| `GC_BUILD_TESTS`        | `ON`    | Build the unit tests                 |
| `GC_BUILD_DOCS`         | `ON`    | Add the `docs` target (Doxygen)      |
| `GC_WARNINGS_AS_ERRORS` | `OFF`   | Treat compiler warnings as errors    |

## Controls

| Action                   | How                                              |
|--------------------------|--------------------------------------------------|
| Add a function           | "Add function" button, or `Enter` in an input field |
| Delete a function        | `×` to the right of the field                    |
| Hide / show a graph      | click the eye next to the formula                |
| Change color             | click the color dot                              |
| Pan                      | drag with the left mouse button                  |
| Zoom                     | mouse wheel or trackpad pinch (around the cursor), `+` / `−` keys, or the `+` / `−` buttons (hold to repeat) |
| Zoom only X / only Y     | on a macOS trackpad, spread or pinch the fingers sideways / up and down; diagonally zooms both |
| Back to the origin       | `Home` or the "Reset" button                     |
| Hide / show the sidebar  | `Cmd+B` on macOS, `Ctrl+B` elsewhere, or the sidebar icon in its header (and in the corner while hidden) |
| Change the basis         | drag the tip of î or ĵ (it clicks onto round values when close to one; hold `Shift` to move freely), or edit them under "Coordinate basis" |
| Standard basis again     | "Standard" under "Coordinate basis"              |
| Rotate the plane         | type an angle next to "Rotate" (`30`, `-45`, `pi/6`), pick ° or rad, press "Rotate" or Enter; positive is counter-clockwise |

## Formula syntax

| What               | How to write it                                                 |
|--------------------|-----------------------------------------------------------------|
| Operators          | `+  -  *  /  ^`, parentheses `( )`                              |
| Multiplication     | may be omitted: `2x`, `3(x+1)`, `(x-1)(x+1)`, `2pi`, `x sin(x)`, `ax` |
| Trigonometry       | `sin cos tan cot sec csc`, `asin acos atan`                     |
| Hyperbolic         | `sinh cosh tanh asinh acosh atanh`                              |
| Exponent, logs     | `exp`, `ln` (= `log`), `log10`, `log2`                          |
| Roots, abs         | `sqrt`, `cbrt`, `abs`, `sign`                                   |
| Rounding           | `floor`, `ceil`, `round`, `rint`                                |
| Variadic           | `min(a, b, …)`, `max(…)`, `sum(…)`, `avg(…)`                    |
| Constants          | `pi`, `e`, `tau`                                                |
| Comparisons        | `<  >  <=  >=  ==  !=`, logic `&&  \|\|`, conditional `cond ? a : b` |
| Left-hand side     | `y = …` or `f(x) = …` is allowed                                |
| Parameters         | any other letter, maybe with a subscript: `a`, `k2`, `a_1`; each gets a slider |
| Parametric curves  | `(f(t), g(t))`, e.g. `(cos(t), sin(t))`; t runs from 0 to 2π unless changed |
| Implicit curves    | an equation in x and y: `x^2 + y^2 = 1`, `x y = 1`, `x = 2`      |

Examples: `x^3 - 3x`, `e^(-x^2)`, `sqrt(abs(x))`, `x > 0 ? ln(x) : 0`, `y = 3cos(2x)/x`,
`a x^2 + b x + c`, `(t cos(t), t sin(t))`.

## Project layout

```
xplot/
├── CMakeLists.txt              top-level CMake: options, subdirectories
├── cmake/
│   ├── Dependencies.cmake      FetchContent: SFML, ImGui, ImGui-SFML, muparser, GoogleTest
│   ├── Packaging.cmake         install rules + installers (CPack)
│   └── CompilerWarnings.cmake  strict warnings for the project's own targets
├── src/
│   ├── main.cpp                entry point
│   ├── app/                    window, main loop, asset lookup
│   ├── concurrency/            thread pool (gc_concurrency)
│   ├── math/                   parsing, evaluation, pretty-printing (gc_math)
│   ├── platform/               OS-specific code, one file per OS: display scale, pinch, dialogs (gc_platform)
│   ├── plot/                   graph model, camera, grid, SFML renderer (gc_plot)
│   └── ui/                     Dear ImGui interface (gc_ui): widgets/ (Button, Text, Style, Card…),
│                               sidebar/ (its sections), theme, fonts
├── .github/workflows/          CI: builds the installers for all platforms
├── packaging/                  installer scripts (package.sh, package.ps1, package.bat), icons,
│                               Info.plist, Windows resources, Linux .desktop + .run installer
├── scripts/                    run.sh / test.sh / docs.sh: one-command setup + run / test / docs;
│                               common.sh: dependency installation shared by all scripts
├── tests/                      unit tests (GoogleTest)
├── assets/fonts/               Inter and STIX Two Math + licenses
└── docs/                       architecture notes, screenshots and the Doxygen target
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the code is organised.

## Libraries

| Library | Version | Used for |
|---------|---------|----------|
| [SFML](https://www.sfml-dev.org) | 3.0.2 | window, input, 2D rendering |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.91.9 | user interface |
| [ImGui-SFML](https://github.com/SFML/imgui-sfml) | 3.0 | ImGui ↔ SFML backend |
| [muparser](https://github.com/beltoforion/muparser) | 2.3.5 | parsing and evaluating expressions |
| [GoogleTest](https://github.com/google/googletest) | 1.18.0 | unit tests |

Fonts: [Inter](https://rsms.me/inter/) and [STIX Two Math](https://www.stixfonts.org),
both under the SIL Open Font License 1.1 (license texts are in `assets/fonts`).
