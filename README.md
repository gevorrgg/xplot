<p align="center">
  <img src="packaging/icons/icon-256.png" width="128" alt="XPlot icon">
</p>

<h1 align="center">XPlot</h1>

<p align="center">
  <b>A fast, native graphing calculator for the desktop.</b><br>
  Type a formula, see it typeset and plotted instantly — functions, parametric and implicit curves, in any basis.
</p>

<p align="center">
  <img alt="C++23" src="https://img.shields.io/badge/C%2B%2B-23-00599C?style=flat-square&logo=cplusplus&logoColor=white">
  <img alt="Platforms" src="https://img.shields.io/badge/platform-macOS%20%C2%B7%20Windows%20%C2%B7%20Linux-555?style=flat-square">
  <a href="https://github.com/gevorrgg/xplot/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/gevorrgg/xplot/build.yml?branch=main&style=flat-square&label=build"></a>
  <a href="https://github.com/gevorrgg/xplot/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/gevorrgg/xplot?style=flat-square&color=2ea44f"></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue?style=flat-square"></a>
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#download">Download</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#formula-syntax">Formula syntax</a>
</p>

<p align="center">
  <img src="docs/screenshots/overview.png" width="100%" alt="XPlot on macOS: a function with parameters, a parametric curve and a circle, with their intersections marked">
  <br>
  <sub>A function with parameters, a parametric curve and an implicit circle — every intersection and axis crossing marked.</sub>
</p>

<table>
  <tr>
    <td width="25%" valign="top">
      <h3>✍️ Typeset formulas</h3>
      Type <code>sqrt(abs(x))</code>, read √|𝑥| — set in STIX Two Math as you type, with clear error messages.
    </td>
    <td width="25%" valign="top">
      <h3>🎚️ Live parameters</h3>
      Any extra letter becomes a slider. Drag it, set a step, or press ▶ to animate.
    </td>
    <td width="25%" valign="top">
      <h3>➰ Every kind of curve</h3>
      <code>y = f(x)</code>, <code>(x(t), y(t))</code> and equations like <code>x² + y² = 1</code>.
    </td>
    <td width="25%" valign="top">
      <h3>⚡ Native and fast</h3>
      C++23 on all CPU cores, pixel-sharp on Retina and 4K, light or dark, in any basis î, ĵ.
    </td>
  </tr>
</table>

## Features

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/parameters.png" alt="Parameter sliders for a quadratic and a sine">
      <br><sub><code>a x^2 + b x + c</code> and <code>k sin(x)</code> with four sliders</sub>
      <h3>Parameters with sliders</h3>
      Any letter other than x is a parameter: type <code>a sin(bx) + c</code> and sliders for
      𝑎, 𝑏 and 𝑐 appear. Drag them, type a value, the bounds or a step (the slider then
      moves by whole steps), or press ▶ to sweep a parameter back and forth.
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/parametric.png" alt="A three-petal rose and a Lissajous curve">
      <br><sub>A three-petal rose and a Lissajous figure</sub>
      <h3>Parametric curves</h3>
      <code>(cos(3t), sin(2t))</code> draws the curve traced by (𝑥(𝑡), 𝑦(𝑡)) for 𝑡 from 0
      to 2π, or any range you type under it.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/implicit.png" alt="A lemniscate, an elliptic curve and a circle">
      <br><sub>A lemniscate, <code>y^2 = x^3 - 4x</code> and a circle of radius √𝑟</sub>
      <h3>Implicit curves</h3>
      An equation in x and y — <code>x^2 + y^2 = 4</code>, <code>y^2 = x^3 - x</code>,
      <code>sin(x) = cos(y)</code> — draws every point where both sides are equal, closed
      loops and separate branches included. <code>y = …</code> without y on the right stays
      an ordinary function. A curve is found where the two sides cross, so one where they
      only touch — <code>x^2 + y^2 = 0</code>, <code>(x - y)^2 = 0</code> — is not drawn;
      the sidebar then says that no curve was found.
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/basis.png" alt="The plane drawn in a skewed basis">
      <br><sub>The grid and every graph follow î and ĵ</sub>
      <h3>Any basis</h3>
      Type the components of î and ĵ or drag their arrows, and the grid, the axes and every
      graph are rebuilt — y = f(x) is drawn at x·î + f(x)·ĵ. Presets (rotation, shear,
      60° lattice, stretch, swapped axes) animate smoothly; the determinant shows how areas
      and orientation change.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/dark.png" alt="XPlot in the dark theme">
      <br><sub>The same graphs in the dark theme</sub>
      <h3>Dark theme</h3>
      Follows the system's appearance and switches with it. The moon / sun button in the
      top right corner overrides it: the dark theme spreads from the button in a circle
      with a soft shadow, and the light one pulls it back in. The button fades a few
      seconds after the start — move the mouse into the corner to bring it back.
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/focus.png" alt="The plot with the sidebar hidden">
      <br><sub>The sidebar hidden with <code>Cmd+B</code></sub>
      <h3>Focus on the plot</h3>
      On macOS the sidebar floats as a rounded island with the plot showing through and
      holds the window buttons in its corner, as in System Settings; on Windows and Linux
      it is docked to the window edge. It slides away with <code>Cmd+B</code> /
      <code>Ctrl+B</code>.
    </td>
  </tr>
  <tr>
    <td colspan="2" valign="top">
      <h3>And also</h3>
      <ul>
        <li><b>Intersections</b> of any two curves — functions, parametric or implicit — are marked, and so are their crossings with the axes, in the graph's color; hover one to read its coordinates.</li>
        <li><b>Exponential zoom</b> around the cursor with the wheel, pinch, keys or buttons; on a macOS trackpad a sideways pinch zooms only X, a vertical one only Y.</li>
        <li><b>Smart grid</b>: 1–2–5 × 10ⁿ steps, labels with just enough precision, <code>2·10⁶</code> at extreme zoom.</li>
        <li><b>Correct discontinuities</b>: <code>tan(x)</code>, <code>1/x</code>, <code>sqrt(x)</code> draw no false vertical lines.</li>
        <li><b>Multithreaded and cached</b>: curves and intersections use all CPU cores, and a still window draws nothing.</li>
        <li><b>Native resolution</b> on Retina and 4K; set <code>GC_UI_SCALE=2</code> on Linux 4K displays. The interface adapts when the window moves to a display with another scale.</li>
        <li><b>Many graphs</b>, each with its own color — click the dot to change it, the eye to hide it.</li>
      </ul>
    </td>
  </tr>
</table>

## Download

Ready-made installers for every platform are on the
[**Releases**](https://github.com/gevorrgg/xplot/releases/latest) page:

| Platform | File |
|----------|------|
| macOS 13.3+ (Apple Silicon and Intel) | `XPlot-2.3.4-macOS.dmg` |
| Windows 10+ | `XPlot-2.3.4-Windows.exe` (installer) or `…-Windows.zip` (portable) |
| Linux | `xplot-2.3.4-linux-x86_64.run` (any distribution), `.deb`, `.rpm` |

The macOS app is not notarized: the first time, right-click it and choose **Open**.
See [Desktop app and installers](#desktop-app-and-installers) for details.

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
| macOS    | `./packaging/package.sh`   | `XPlot-2.3.4-macOS.dmg`                            |
| Windows  | `packaging\package.bat` (double-click) or `.\packaging\package.ps1` | `XPlot-2.3.4-Windows.exe` (installer), `…-Windows.zip` (portable) |
| Linux    | `./packaging/package.sh`   | `xplot-2.3.4-linux-<arch>.run` (any distribution), `.deb`, and `.rpm` on Fedora/openSUSE |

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
sh xplot-2.3.4-linux-x86_64.run        # for you, into ~/.local (no root)
sudo sh xplot-2.3.4-linux-x86_64.run   # for all users, into /usr/local
sh xplot-2.3.4-linux-x86_64.run --help # --prefix DIR, --uninstall, --yes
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
`v2.3.4` also publishes them as a GitHub Release. The macOS app there is
universal (Apple Silicon and Intel); the Linux packages are built on Ubuntu
22.04, so they run on that and newer distributions.

All third-party libraries are linked statically, so a package contains only the
app, its fonts, the icon and the licenses. Packaging files live in `packaging/`
(regenerate the icons with `python3 packaging/make_icons.py`, on a Mac with Xcode 26
or newer) and `cmake/Packaging.cmake`.

### Tests

The unit tests use [GoogleTest](https://github.com/google/googletest):

```bash
ctest --test-dir build --output-on-failure
# or run the binary directly, e.g. with a filter:
./build/tests/gc_tests --gtest_filter='Formatter.*'
```

The code is multithreaded, so CI also runs the tests under ThreadSanitizer and
under AddressSanitizer with UBSan. To do the same locally (GCC or Clang):

```bash
BUILD_DIR=build-tsan GC_SANITIZE=thread ./scripts/test.sh
BUILD_DIR=build-asan GC_SANITIZE=address,undefined ./scripts/test.sh
```

### Documentation

`./scripts/docs.sh` generates one HTML site with this README, the
[architecture notes](docs/ARCHITECTURE.md) and the API reference from the
Doxygen comments in `src/`. It installs [Doxygen](https://www.doxygen.nl) if it
is missing (through Homebrew on macOS) and uses Graphviz for diagrams when it
is installed:

```bash
./scripts/docs.sh --open          # → build/html/index.html
# or, with Doxygen already installed:
cmake --build build --target docs
doxygen                           # the same without CMake: no version number, no diagrams
```

The settings are in the [Doxyfile](Doxyfile). Doxygen warns about everything public
that has no comment, so a run that prints no warnings means the reference is complete.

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
| Dark / light theme       | follows the system; or the moon / sun button in the top right corner — it fades a few seconds after the start and comes back when the mouse is near the corner |
| Hide / show the sidebar  | `Cmd+B` on macOS, `Ctrl+B` elsewhere, or the sidebar icon at the top of the panel (next to the window buttons on macOS, in the corner elsewhere, while hidden) |
| Resize the sidebar       | drag its right edge; far to the left hides it, a double click restores the default width |
| Move the window (macOS)  | drag an empty part of the strip along the top; double-click it to zoom (or minimise, as set in System Settings) |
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
| Left-hand side     | `y = …` or `f(x) = …` is allowed; `sin(x) = 0.5` (a built-in function on the left) is an equation |
| Parameters         | any other letter, maybe with a subscript: `a`, `k2`, `a_1`; each gets a slider. `2x3` is 2·x₃, a parameter; the sidebar points it out |
| Powers             | `x^2^3` is `x^(2^3)`; a chain of powers is shown with carets, not superscripts |
| Parametric curves  | `(f(t), g(t))`, e.g. `(cos(t), sin(t))`; t runs from 0 to 2π unless changed |
| Implicit curves    | an equation in x and y: `x^2 + y^2 = 1`, `x y = 1`, `x = 2`; one `=` only |

Examples: `x^3 - 3x`, `e^(-x^2)`, `sqrt(abs(x))`, `x > 0 ? ln(x) : 0`, `y = 3cos(2x)/x`,
`a x^2 + b x + c`, `(t cos(t), t sin(t))`.

## Project layout

```
xplot/
├── CMakeLists.txt              top-level CMake: options, subdirectories
├── Doxyfile                    settings of the generated documentation
├── LICENSE                     MIT
├── THIRD-PARTY-LICENSES.txt    licenses of the libraries built into the app
├── cmake/
│   ├── Dependencies.cmake      FetchContent: SFML, ImGui, ImGui-SFML, muparser, GoogleTest
│   ├── patches/                small fixes applied to SFML when it is fetched
│   ├── Packaging.cmake         install rules + installers (CPack)
│   └── CompilerWarnings.cmake  strict warnings for the project's own targets
├── src/
│   ├── main.cpp                entry point
│   ├── app/                    window, main loop, frame scheduling, asset lookup, theme transition
│   ├── concurrency/            thread pool (gc_concurrency)
│   ├── math/                   parsing, evaluation, pretty-printing (gc_math)
│   ├── platform/               OS-specific code, one file per OS: display scale, window size and resizing,
│   │                           pinch, dialogs, appearance (gc_platform)
│   ├── plot/                   the scene, picking and colors (gc_plot), and in folders:
│   │                           graphs/ (what was typed), curves/ (sampling, tracing, intersections),
│   │                           view/ (camera, basis, dragging), rendering/ (grid, renderer),
│   │                           geometry/ (vectors, matrices, lines)
│   └── ui/                     Dear ImGui interface (gc_ui): widgets/ (Button, Text, Style, Card…),
│                               sidebar/ (its sections), theme, fonts
├── .github/workflows/          CI: builds the installers for all platforms
├── packaging/                  installer scripts (package.sh, package.ps1, package.bat), icons,
│                               Info.plist, Windows resources, Linux .desktop + .run installer
├── scripts/                    run.sh / test.sh / docs.sh: one-command setup + run / test / docs;
│                               common.sh: dependency installation shared by all scripts
├── tests/                      unit tests (GoogleTest)
├── assets/fonts/               Inter and STIX Two Math + licenses
└── docs/                       architecture notes, screenshots, namespace descriptions, the Doxygen target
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

## License

XPlot is released under the [MIT License](LICENSE). The libraries built into it keep
their own licenses, collected in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).
Portions of this software are copyright © 2023 The FreeType Project
([freetype.org](https://freetype.org)). All rights reserved.
