# Architecture

## Where to start reading

Follow one frame, from the window down to the pixels:

1. `src/main.cpp` starts the application.
2. `Application::run()` is the main loop.
3. `Application::render_frame()` shows everything that happens in one frame.
4. `Graph::compile()` turns the typed text into a function or a curve.
5. `Scene::update()` computes the curves and their intersections.
6. `PlotRenderer::draw()` draws them.

Everything else is a detail of one of these steps.

| I want to change…            | Look in                      |
|------------------------------|------------------------------|
| formula syntax               | `src/math/`                  |
| how curves are computed      | `src/plot/curves/`           |
| zoom, panning, the basis     | `src/plot/view/`             |
| how the plot looks           | `src/plot/rendering/`        |
| the sidebar                  | `src/ui/sidebar/`            |
| behavior of one OS           | `src/platform/`              |

## Layers

The code is split into layers. Each one depends only on the layers below it:

```
        app          window, main loop, event handling
       ╱   ╲    ╲
     ui     │    platform     OS-specific services            (library gc_platform)
       ╲   ╱
       plot          graphs, camera, grid, scene, renderer    (library gc_plot)
       ╱   ╲
    math    concurrency       muparser wrapper / thread pool  (gc_math, gc_concurrency)
```

`gc_math`, `gc_concurrency` and `gc_plot` are static libraries with no ImGui
dependency, which makes them easy to test. The interface is the static library
`gc_ui`; its widgets are tested too, on a headless ImGui context.
`gc_platform` depends only on SFML and knows nothing about plots; it is the only
code that differs between operating systems.

## math — formulas

| File | Responsibility |
|------|----------------|
| `Tokenizer`  | Lexer: splits text into numbers, names, operators and parentheses, and runs of unknown letters into one-letter names (`ax` → `a x`). Evaluates nothing. |
| `Expression` | Wrapper around muparser. `Expression::compile(text, variable)` returns `std::expected<Expression, std::string>`: either a function of `x` (or `t`) or a readable error message. Other letters are parameters with values set from outside. `split_coordinates()` recognises a parametric curve `(f(t), g(t))`. |
| `Formatter`  | `math::to_pretty_math(text)` turns `x^2 - 2*x` into `𝑥² − 2𝑥` using Unicode characters. |
| `NumberFormat` | Numbers for axis labels and readouts: a real minus sign, `2·10⁻⁵` for `2e-05`, as many digits as asked for. |
| `ExpressionPool` | Thread-safe access to one function: each thread leases its own copy (`Expression::clone()`), created on demand and reused, with the latest parameter values. |

**Why muparser plus a lexer of our own.** muparser does all the parsing and
evaluation. The lexer only handles two things muparser cannot:

1. **Implicit multiplication.** `math::to_parser_syntax("2x(x+1)")` inserts the asterisks
   (`2*x*(x+1)`) before the text reaches the parser. A name followed by `(` is a
   function call unless it is `x`, `pi`, `e`, `tau` or a parameter.
2. **Pretty-printing.** The formatter walks the tokens and picks glyphs:
   variables become math italic (U+1D44E…), simple powers become superscripts,
   `sqrt` becomes `√`, `abs(…)` becomes `|…|`, binary minus becomes a spaced `−`.
   If an exponent cannot be written with superscripts (`2^(x/2)`), it is printed
   as typed — formatting never "breaks" the input.

**Parameters.** As in written math, a run of letters that is not a known name
is a product of one-letter names: `ax` is a·x, `2kpi` is 2·k·π. A letter may
carry a subscript (`a1`, `a_1`, `v_max`). Every name other than the variable,
`x`, `y`, the constants and the functions is a parameter: `compile()` defines it
as a muparser variable with the value 1, and `set_parameter()` changes it.
Runs that start with a function name (`sinx`) or are called (`foo(x)`) are not
split, so they are reported as unknown names rather than guessed.

**Parser lifetime.** muparser keeps pointers to the variable and the
parameters. The parser state therefore lives on the heap (`Expression::Impl`),
the parameter values are sized once before muparser sees them, and
`Expression` is move-only: moving it never changes those addresses.

## plot — model and rendering

**`plot/` — what ties the others together**

| File | Responsibility |
|------|----------------|
| `Scene`        | Curves and intersections for the current view, computed in parallel on the thread pool and cached between frames. |
| `Picking`      | Finds the intersection or curve point near the cursor (for the coordinate readout) and the basis vector tip under it. Points of parametric and implicit curves are found on their traced polylines. `plot::find_point_near()` combines them: a marker first, else the closest curve point. |
| `Palette`      | Curve colors, and the canvas colors of the light and the dark theme (`CanvasTheme`); graph colors darker than a mid tone are lifted on the dark background (`plot::adapt_to_background`). |

**`plot/graphs/` — what the user typed**

| File | Responsibility |
|------|----------------|
| `Graph`        | One function `y = f(x)`, parametric curve `(f(t), g(t))` with its range of t, or implicit curve `F(x, y) = G(x, y)` (compiled as F − G with `Expression::compile_of_xy`): source text, compiled expressions, error, parameters, color, visibility. `set_source()` recompiles immediately. |
| `Parameters`   | The parameters the graphs use, shared by name, each with a value, slider bounds, an optional step (`snap_to_step()` keeps the slider and the sweep on min + k·step) and a play state. `sync_with_graphs()` follows the formulas (an unused parameter is hidden but keeps its value) and gives every graph the values; `animate()` sweeps the playing ones back and forth. |
| `GraphList`    | Ordered list of graphs; hands out unique `GraphId`s and the next palette color. |

**`plot/curves/` — how curves are computed**

| File | Responsibility |
|------|----------------|
| `CurveSampler` | The sample grid (one u per pixel along the u axis, shared by all graphs) and the polylines, split where the function is undefined, crosses an asymptote or jumps. Parametric curves are traced adaptively: t is sampled evenly, then every segment longer than 3 px on screen is halved (up to 10 times); a segment that stays long is checked for a jump (see *Jumps* below). |
| `ImplicitCurve`| Traces F(u, v) = 0 by marching squares on a 6 px grid over the canvas: F at every corner (rows in parallel), crossings on cell edges refined by false position (Illinois), saddles decided by the sign of F at the cell's centre, sign changes across poles (where |F| grows) and across jumps of F (where halving does not bring the values together) skipped, segments chained into polylines and closed loops. Curves where F touches zero without changing sign are not found. |
| `FunctionIntersections`| Where two sampled functions meet: crossings, tangent points and meetings on a domain edge, refined to full precision. |
| `CurveIntersections`| Where curves of any kind meet — parametric and implicit curves, functions, the axes: crossings of their polylines, refined to full precision from the formulas. |

**`plot/view/` — zoom, panning, the basis**

| File | Responsibility |
|------|----------------|
| `Basis`        | A validated basis (î, ĵ) = matrix B. Converts basis coordinates ↔ standard coordinates; interpolation between bases. |
| `AnimatedBasis`| The current basis and its motions: timed transitions (presets), exact rotations by an angle, and gliding after a dragged vector. |
| `Viewport`     | The camera: centre in world (standard) coordinates plus a scale per axis, (sx, sy) pixels per unit. Converts world ↔ screen, pans, zooms smoothly around the cursor — uniformly or along one axis. Knows the canvas (where the plot is drawn) and its focus (the part no panel covers), and is anchored at the focus. |
| `PlotDrag`     | One mouse drag on the plot, from press to release: pans the camera or moves a basis vector, which snaps to round coordinates. |
| `PlotTransform`| Basis ∘ Viewport: basis coordinates ↔ screen. The only mapping the grid, the curves and picking use. |

**`plot/rendering/` — how the plot looks**

| File | Responsibility |
|------|----------------|
| `PlotRenderer` | Draws a frame: minor grid → major grid → axes → labels → curves → intersection markers → basis vectors → highlighted point. |
| `GridSpacing`  | Chooses the grid step (1–2–5 × 10ⁿ) and formats axis labels, with enough digits to tell neighbours apart. |

**`plot/geometry/` — vectors, matrices, lines**

| File | Responsibility |
|------|----------------|
| `Vec2`, `Mat2` | 2D vectors and 2×2 matrices; the polar decomposition M = R(θ)·P. |
| `LineClipping` | Clips an infinite line to a rectangle (Liang–Barsky), for slanted grid lines. |
| `Polyline`     | Builds triangles for a thick line with clean joins. |

**Coordinate systems.** There are three:

    basis coordinates (u, v) ──B──▶ standard (world) coordinates ──Viewport──▶ screen pixels

The functions, the grid and the readouts use basis coordinates; the camera
works in standard coordinates; world Y points up, screen Y down. `Basis` and
`Viewport` are independent — changing the basis does not move the camera, and
zooming does not change the basis — and `PlotTransform` composes them.
Coordinates are `double` so that deep zoom keeps its precision.

**The basis.** B = [î ĵ] has the basis vectors as columns, given in standard
coordinates. The point with coordinates (u, v) is B·(u, v) = u·î + v·ĵ, so the
graph of y = f(x) is the curve x ↦ B·(x, f(x)): the whole plane, grid and
graphs together, undergoes the linear map B. The inverse uses Cramer's rule:
u = (w × ĵ) / det B, v = (î × w) / det B. `Basis::make` only accepts pairs with
|sin∠(î, ĵ)| ≥ 0.02 and sensible lengths, so B is always invertible and well
conditioned; an edit or a drag that would violate this is refused, and the
sidebar says why.

**Grid in any basis.** The grid consists of the lines u = k·s (parallel to ĵ)
and v = k·s (parallel to î). The distance between u = k and u = k + 1 is the
unit cell's area over its side along ĵ, |det B| / |ĵ|; each family's step s is
chosen from that on-screen distance, so lines never crowd however skewed the
basis is. The visible k come from the canvas corners (u and v are linear, so
their extremes over the canvas are at corners), and each line is clipped to the
canvas. Tick labels sit where their line crosses the axis and slide along the
line when the axis scrolls off screen — with the standard basis this is exactly
the familiar behaviour. A label an intersection marker would cover moves to the
other side of its axis, unless a marker covers it there too.

**Animating between bases.** Blending matrices entry by entry can pass through
a singular matrix (halfway from +90° to −90° rotation is the zero matrix).
`Basis::interpolate` instead splits each matrix into a rotation and a symmetric
positive definite stretch (polar decomposition, M = R(θ)·P), turns θ the short
way and blends P linearly; blends of positive definite matrices stay positive
definite, so every intermediate basis is invertible.

A mirrored target (det B changes sign) cannot be reached inside the plane —
any path would cross det = 0 — so the plane turns over in space like a page
and is shown from above. With N = B₁·B₀⁻¹, the polar decomposition N = Q·P
gives a reflection Q in a line at angle φ and a stretch P. Then C = Q·B₁ =
P·B₀ keeps B₀'s orientation, and

    B(t) = R(φ)·diag(1, cos πt)·R(−φ) · rigid(B₀ → C, t)

turns the plane by πt about that line (lengths across it scale by cos πt and
come out mirrored) while the rigid path does the rest; at t = 1 the turn is Q
and B = Q·C = B₁. Taking the axis from N itself leaves the rigid part no
rotation to do: "swap x ↔ y" is a pure turn about the diagonal y = x. Halfway
the plane is edge-on; |cos πt| is kept just above zero there so that every
intermediate basis stays valid.

**Rotation by an angle.** `Basis::rotated(θ)` is R(θ)·B: lengths, angles and
det B are kept, so the result is always valid. `AnimatedBasis::rotate_by(θ)`
animates R(θ·e(t))·B₀ with smoothstep easing e — through the whole angle, so
270° really turns three quarters of the way round instead of −90° the short
way, as interpolating to the end position would. Rotations add up: a new one
starts where the previous one was heading. The sidebar reads the angle with
`math::evaluate_constant` (any constant expression, `pi/6`), in degrees or
radians; switching the unit converts the typed angle, showing radians as
fractions of π where it can.

**Exponential zoom.** Every input (wheel notch, pinch step, key, button) is
turned into an exponent in `plot/view/Zoom.hpp`, and the scale is multiplied by
e^exponent. Equal inputs therefore always change the scale by the same ratio,
at any zoom level, and zooming in and back out returns exactly to the start.

**High-DPI / 4K rendering.** Everything is drawn in physical pixels.
`platform/DisplayScale` reports the display's pixels per logical point (2 on Retina
and 4K, 1.5 at 150 % on Windows; override with `GC_UI_SCALE`), and
`Application::apply_pixel_scale()` passes that factor to the fonts (rasterised at full size), the ImGui theme
(`ScaleAllSizes`), the sidebar, the plot renderer (line widths, labels) and the
viewport (default scale), so the window looks the same size on any screen but
uses every pixel. On macOS SFML 3 supports this but switches it off at window
creation; `cmake/patches/SfmlMacHighDpi.cmake` turns it on when SFML is fetched.
`platform/WindowSizing` sizes the window to match, but never larger than the
screen. When the window moves to a display with another scale,
`Application::follow_display_scale()` does both again.

**Trackpad pinch.** SFML does not report pinch gestures, so on macOS
`platform/PinchGesture_macos.mm` installs an `NSEvent` local monitor for magnify
events and hands them to `Application`, which applies them with
`Viewport::zoom_immediately()` — without animation, so the plot follows the
fingers. Other platforms use a no-op implementation (`PinchGesture_none.cpp`).

**Directional pinch.** The camera is anisotropic: screen = c + diag(sx, −sy)·(w − c),
so the X and Y scales change independently, and `PlotTransform` uses the screen
matrix M = diag(sx, −sy)·B — the grid then picks its step for each family of
lines separately and adapts on its own. Magnify events say *how much* the
fingers spread but not along which axis, so the view also receives indirect
trackpad touches (`allowedTouchTypes |= NSTouchTypeMaskIndirect`), and each
pinch step carries the offset between the same two fingers before and after
it, in trackpad points. `zoom::compute_pinch_factors` zooms each axis by how much the
fingers spread along it:

    factorₓ = (|afterₓ| + s) / (|beforeₓ| + s),   likewise for y   (s = 6 pt ≈ 2 mm)

so spreading sideways zooms X, up and down zooms Y, diagonally both — with any
grip: a thumb-and-index pinch is never horizontal, but its spread can be. The
softening s keeps the ratio sane for nearly level fingers. An axis along which
the fingers moved apart much less than along the other (below 20 %, fully from
45 %, smoothstep in between) is faded out, so a one-axis pinch does not drift
on the other axis. Without touches the pinch is uniform, e^(log(1 + m)).
`GC_DEBUG_PINCH=1` prints every step. Windows reports a pinch as Ctrl+wheel,
without a direction, and SFML reports none on Linux, so there the zoom is
always uniform.

**Smooth zoom.** The mouse wheel changes the *target* scale, and
`Viewport::update(elapsed_seconds)` moves the current scale towards it exponentially in log
space every frame. This is independent of the frame rate, and the point under the
cursor stays put.

**Asymptotes.** If the value jumps from above the visible range of v to below it
(or back) between two neighbouring samples, it is treated as a discontinuity and the line is
not connected. That is why `tan(x)` and `1/x` have no false vertical lines.

**Jumps.** A jump inside the visible range (`floor(x)`, `sign(x)`) is no
asymptote. Where neighbouring samples are more than 4 px apart on screen, the
segment between them is halved, keeping the half that changes more. A continuous
function, however steep, gets shorter with each halving and is connected once it
is within 2 px; a jump keeps its height, and after 20 halvings the line is broken
there, each side reaching up to the jump. 20 is enough to keep `atan(100000x)`,
which rises 300 px within 1/100 px, in one piece. A check runs at most once per
pair of neighbouring samples, so a function costs at most 20 evaluations per
sample more, however many jumps it has (`JumpFinder`, `PolylineBuilder`).
Parametric curves do the same with a segment that stays longer than 3 px after
their adaptive refinement, and implicit curves with every crossing they find (30
halvings of the interval around it).

**Intersections.** All graphs are sampled on the same grid, so for a pair the
difference d = f − g is known at every sample. `plot::find_intersections` looks for

- sign changes of d — refined by bisection with exact evaluations. If |d| does
  not shrink to rounding error, the sign change was a jump or an asymptote
  (`tan x` against `0`, `floor x` against `0.5`) and is dropped;
- local minima of |d| that are small for the local slope — refined by
  golden-section search and kept only if d reaches zero: tangent points
  (`sin x` and `1`), which have no sign change;
- edges of the common domain (`sqrt x` and `x/2` at 0), found by bisection on
  definedness.

Runs where d is exactly zero (coinciding curves) have no isolated points and
are skipped. Points are in basis coordinates, so they follow the basis.

A pair with a parametric or implicit curve has no common grid. There
`plot::find_curve_intersections` starts from the crossings of the two polylines on
screen, found through a 16 px spatial grid, and refines each from the formulas:
a curve traced along a parameter (a function along u, a parametric curve along
t, an axis) against one given by an equation (a function as v − f(u), an
implicit curve as F, an axis as v or u) is one equation E(p(s)) = 0, bracketed
by the segment and solved by false position — a sign change that does not
shrink is a pole and is dropped; two implicit curves are solved by Newton's
method in (u, v), two parametric ones in (s, t). A point that moves more than
3 px from its crossing is dropped. The axis crossings of these curves are found
the same way, against each axis as a curve. Points where curves only touch are
not found.

**Parallelism and caching.** `Scene::update()` runs once per frame and does
only the work that is needed: a still frame costs nothing; editing one formula
resamples that graph only and searches only its pairs; a new view (pan, zoom, basis) resamples all. The work
goes to a `concurrency::ThreadPool` (hardware threads − 1 workers, the calling
thread helps):

1. every function is cut into chunks of ≥ 256 samples, evaluated in parallel;
2. polylines are built, one task per function;
3. parametric curves are traced, one task per curve; implicit curves one at a
   time, each with its grid evaluated on all threads;
4. intersections are found, one task per pair of graphs, and the axis
   crossings — for a function its zeros (a meeting with v = 0, found like an
   intersection) and the value at u = 0 — one task per graph.

A graph's revision changes with its formula, its parameter values and its
range of t, so moving a slider resamples only the graphs that use it. The
points found for each pair, and for each graph on the axes, are kept under the
ids and revisions they were found for: with n graphs, a playing parameter in one
of them costs n searches per frame instead of n(n + 1)/2.

muparser keeps its variable and stack inside the parser, so one instance
cannot be evaluated by two threads: each task leases its own copy from the
graph's `math::ExpressionPool`. Copies are compiled under the pool's lock and
reused. `update()` returns only when all tasks are done, so the renderer and
picking read the scene without locks. The thread-related tests also pass under
ThreadSanitizer.

## ui — interface (library gc_ui)

The interface is built in three layers: ImGui itself, a thin layer of widgets
on top of it (`ui/widgets/`), and the sidebar's sections built from those
widgets (`ui/sidebar/`).

| File | Responsibility |
|------|----------------|
| `ImGuiSession` | RAII: initialises and shuts down ImGui-SFML. |
| `Fonts`        | Loads Inter (UI) and STIX Two Math (formulas) into the ImGui atlas. |
| `Theme`        | Rounding and padding; the light and dark colors (`ui::set_dark_theme`, `ui::colors()`, `ui::display_color()` for graph colors). |
| `ThemeSwitch`  | Which theme is in use: follows the system's appearance, until the moon / sun button in the top right corner overrides it (until the system changes again). The button shows for 3 s at start, then fades, and returns while the mouse is near the corner. |
| `Sidebar`      | The panel's frame: island, show/hide animation, header, scroll area, and the order of the sections. On macOS the window buttons sit in the island's top left corner, the hide button ends their row, and the button that shows the hidden panel stands next to them. |
| `HoverLabel`   | The coordinate bubble next to the highlighted point. |
| `Cursor`       | The pointing hand over every clickable item (text fields keep the I-beam, scrollbars the arrow). |
| `AngleFormat`  | Angles as editable text: `30`, `pi/6`. |
| `PointText`    | A point's coordinates as text, with enough digits to tell neighbouring pixels apart at the current zoom. |

**Widgets (`ui/widgets/`).** ImGui is immediate-mode: every frame the code
calls `ImGui::Button(...)` and learns whether it was clicked. Its styling is a
stack of `Push…`/`Pop…` calls that must be balanced by hand. The widget layer
keeps the immediate mode and hides the stack:

```cpp
if (Button("Reset").tooltip("Back to the origin")) viewport.reset();
if (Button("×").id("delete").square().ghost().text_color(ui::colors().text_muted)) remove();
Text(graph.error()).error().wrapped();
const InputState source_input = TextInput("source", text).hint("e.g. sin(x)").focus(should_focus);

const Card card("##card", {.accent = graph.color()});   // ends at the closing brace
const Style style = Style().padding(14, 12).rounding(9); // restored at the closing brace
```

| File | Responsibility |
|------|----------------|
| `Context`    | The fonts and the display scale every widget uses; `to_pixels()` converts logical points to pixels. Installed once by `Application`. |
| `Style`      | Scoped style changes: pushed by the chain, popped by the destructor (or `restore()`), in logical points. |
| `Widgets`    | `Text`, `Button`, `IconButton`, `Segmented`, `Checkbox`, `TextInput`, `NumberFields`, `Section`, `FlowRow`, `IdScope`, `Indented`, and the anchored `tooltip()`. |
| `Containers` | `Island` (the floating windows), `Card` (a function's box with its color strip), `ScrollArea` (smooth scrolling, auto-hiding scrollbar). |
| `Icons`      | Line icons drawn with the draw list: the sidebar glyph, open and shut eyes, play and pause, moon and sun. |

A widget is configured by a chain of calls on a temporary — the setters
exist only on temporaries (`&&`-qualified), so it cannot be stored and drawn
out of order — and drawn when its result is read (`if (Button(…))`,
`const InputState source_input = TextInput(…)`) or, when it is not, by its destructor
at the end of the statement. Containers begin in their constructor and end
in their destructor, so their contents are the code in between. A window's
style (`Island`) is restored right after `ImGui::Begin`, so it does not leak
into the tooltips opened from it.

**Sidebar sections (`ui/sidebar/`).**

| File | Responsibility |
|------|----------------|
| `FunctionList` | The function cards (color dot → color picker, field, eye → show/hide, × → delete, formula preview, range of t for a parametric curve) and "Add function". |
| `ParameterList`| A card per parameter: play/pause, the value, the step, a slider between editable bounds. |
| `BasisEditor`  | î and ĵ fields, determinant, presets, rotation by an angle, "Show î and ĵ". |
| `Examples`     | Example functions as typeset chips. |
| `SyntaxHelp`   | The collapsible syntax reference. |
| `Footer`       | Reset and zoom buttons, the cursor's coordinates. |

**Floating sidebar (macOS).** On macOS (`platform::prefers_floating_sidebar`)
the panel is an island: inset 10 pt from the window edges, 16 pt corners, a
hairline edge, a soft shadow (layered rounded rectangles on ImGui's background
draw list) and a slightly translucent background through which the plot shows.
The plot's canvas is then the whole window, and its *focus* — what the island
leaves uncovered — anchors the view: the origin after "Reset", the zoom
buttons' centre and the sliding axis labels all stay in the open part. Mouse
input over the island goes to the panel, not to the plot. Elsewhere the panel
is docked to the left edge and canvas and focus coincide.

**Hiding the sidebar.** `Sidebar::toggle()` (header button, the corner
button while hidden, Cmd+B / Ctrl+B) animates a reveal value over 0.45 s with
cubic ease-in-out (the same curve both ways, so a toggle mid-way turns the
panel around where it is): the panel slides left past the window edge while it
fades out completely, the corner button fades in, and the plot's focus grows
by the same amount every frame. `Viewport::set_canvas` (`Keep::ScreenPositions`)
keeps the world → screen mapping when the focus changes — it moves the world
point at the anchor along with the anchor — so the plot stays still and more
of it is revealed, instead of sliding by half the panel's width. A resized
window is different (`Keep::Centre`): what was in the middle of the plot stays
in the middle.

**Resizing the sidebar.** The width belongs to the user, as in VS Code: the
window's size does not change it, except that a narrow window leaves the plot
at least 300 pt. A strip over the panel's right edge, an ImGui window of its
own, takes the drag. Below half the minimum width the panel hides, and
returns when dragged back in the same motion; a double click restores the
default. The strip shows a thin grey line once the mouse has rested on it for
0.3 s.

**Smooth scrolling** (`ScrollArea`). The sidebar's list turns ImGui's wheel scrolling off
(`NoScrollWithMouse`) and scrolls itself: a wheel notch or a trackpad delta
moves a target (the same distance per notch as ImGui), and each frame the
view covers 1 − e^(−dt/τ) of the way to it (τ = 75 ms), independent of the
frame rate. Scrolling by other means — the scrollbar, a field brought into
view by the keyboard — is noticed and adopted as the new target. The
scrollbar itself behaves like a macOS overlay scrollbar: its colours are
faded to transparent (pushed just before `BeginChild`, where ImGui draws it)
and fade in over 0.15 s only while the cursor is over its strip or it is
being dragged; its space stays reserved, so nothing shifts when it appears.
The area reaches 12 pt into the panel's right padding and pads its content
by 6 pt, so the scrollbar sits near the edge, clear of the cards' buttons; the
panel's content width is locked (`IslandOptions::lock_content_width`), or that
overhang would let it scroll sideways.

**Fonts and Unicode.** Math italic letters live outside Unicode's Basic
Multilingual Plane (U+1D400+), so ImGui is compiled with `IMGUI_USE_WCHAR32`
(see `cmake/Dependencies.cmake`).

**Changing the list while drawing it.** Graphs cannot be added or removed while
the panel iterates over them — that would invalidate references. User actions are
collected in `PendingEdits` and applied after the loop.

## platform — operating-system services

Every feature has a portable header and one source file per OS, named
`Feature_macos.mm` / `Feature_windows.cpp` / `Feature_linux.cpp`
(`_none` / `_default` when several OSes share one). `src/CMakeLists.txt`
compiles exactly one per feature, so no other code contains `#ifdef`s for the
platform. Shared logic stays in a portable `Feature.cpp` and calls a
`detail::` function the OS file provides.

| Feature | macOS | Windows | Linux |
|---------|-------|---------|-------|
| `DisplayScale` — pixels per logical point (`GC_UI_SCALE` overrides) | `NSScreen.backingScaleFactor` | `GetDpiForWindow` / 96 | 1 |
| `WindowSizing` — same size in points on any display, within the screen | AppKit sizes in points; only the limits are set | resized in pixels, around the middle when the scale changes | sized in pixels at startup |
| `LiveResize` — frames while a window edge is dragged | `NSWindowDidResize` + a timer in the tracking run loop | window subclass: `WM_SIZE` + `WM_TIMER` | not needed: the event loop is not blocked |
| `WindowVisibility` — whether drawing can be seen | `NSWindow.occlusionState`: also false when covered | not minimised or hidden | always true |
| `ErrorDialog` — fatal startup errors, always also on stderr | `NSAlert` | `MessageBoxW` | stderr only |
| `ExecutablePath` — directory of the running program | `_NSGetExecutablePath` | `GetModuleFileNameW` | `/proc/self/exe` |
| `PinchGesture` — trackpad pinch with direction | `NSEvent` magnify + `NSTouch` | none (arrives as Ctrl+wheel) | none |
| `WindowIcon` — title-bar / taskbar icon | none (bundle icon) | `sf::Window::setIcon` | `sf::Window::setIcon` |
| `Appearance` — platform look: floating or docked sidebar | floating island | docked | docked |
| `Appearance` — the system's dark mode | `NSApp.effectiveAppearance` | `AppsUseLightTheme` in the registry | `gsettings` color scheme / GTK theme, on a background thread |
| `Appearance` — dark title bar | `NSWindow.appearance` | `DWMWA_USE_IMMERSIVE_DARK_MODE` | the window manager's |
| `Appearance` — drawing under the title bar, so it changes with the theme | transparent title bar over a full-size content view, with an empty unified toolbar that insets the window buttons into the floating sidebar's corner (as macOS Tahoe's System Settings); in full screen the buttons keep that place and appear with the menu bar, as in Keynote; a press on an empty part of the strip moves the window (`performWindowDragWithEvent`), a double click zooms or minimises it as set in System Settings | no | no |

**Live resizing.** While an edge is dragged, macOS and Windows run an event loop
of their own inside `pollEvent()`, and the main loop stands still. `LiveResize`
calls back from inside that loop, and the app draws a complete frame for every
size. Three things keep this smooth:

- `sf::Window::getSize()` is only updated by events, which come after the drag;
  `cmake/patches/SfmlLiveWindowSize.cmake` makes it ask the window.
- These frames do not wait for vsync: the edge cannot move on until the frame is
  done, so waiting makes it lag behind the mouse.
- On macOS a frame and the window size it was drawn for may reach the screen at
  different moments. The system would stretch the picture to fit in between,
  and all of it would shake; it is pinned to the top left corner instead
  (`layerContentsPlacement`).

`NativeWindow_macos.hpp` gets the `NSWindow` behind an SFML window for the
Objective-C++ files, which are compiled with ARC.

## app — application

| File | Responsibility |
|------|----------------|
| `Application`     | The window, the main loop, and the wiring between input, model and views. |
| `FrameScheduler`  | When the next frame is worth drawing. Pure logic on times passed in. |
| `FrameTimer`      | How much time a frame advances the animations by. |
| `ThemeTransition` | The new theme spreading over the window. |
| `Assets`          | Where the fonts and icons are. |

`Application` owns the window, the ImGui session, the sidebar, the renderer,
the graph list, the basis and the camera. Member order matters: ImGui is
created after the window and destroyed before it.

**Frames on demand.** A still window draws nothing, which leaves the GPU to
other apps. `FrameScheduler` decides: events and changes of the window's
surroundings (size, system theme, display scale) ask for frames for one more
second, so that clicks settle and fades and tooltips finish; whatever reports
`is_animating()` keeps them coming; a text cursor blinks at 10 frames a second.
The rate is at most 60 a second — in the app itself, as macOS may ignore vsync.
While the window cannot be seen nothing is drawn. Anything new that moves
without input for longer than a second must be added to `Application::choose_pace()`.

One frame:

1. `process_events()` — events go to ImGui and, when the event is over the plot
   and no popup is open, to the plot: a drag that starts on the tip of î or ĵ
   moves that vector, any other drag pans (`PlotDrag`). The tip keeps the offset at which it
   was grabbed, is pulled onto a round coordinate only within 5 points of one
   (magnetic snapping; Shift turns it off), and the basis glides after it
   (`AnimatedBasis::follow`: exponential approach, τ = 30 ms, frame-rate
   independent) — this smooths the steps between mouse events. Positions that
   would make the vectors parallel are skipped. A drag also ends when the
   window loses focus, as its release may never arrive. Then
   wheel/pinch zoom, `Home`, `+`/`−`.
2. `update_theme()` — `ThemeSwitch` follows the system's appearance; when the
   theme changes, the ImGui colors, the renderer's `CanvasTheme` and the
   title bar switch, before anything of the frame is drawn. The switch waits
   one frame: that frame is drawn in the old theme and captured into a texture
   (`ThemeTransition::capture`, before `display()`). From then on the old
   picture is drawn over each frame through a fragment shader that cuts out a
   circle growing from the theme button (0.7 s, eased in and out, a soft
   1.5 px edge, and a 28-point shadow cast by the circle on the layer below),
   so the dark theme spreads over the window; to the light
   theme it runs backwards, the old picture kept only inside a circle that
   shrinks into the button. The picture's alpha is ignored: the translucent
   sidebar leaves the window's alpha below 1, and the new theme would show
   through it. A resize ends it;
   without shaders the theme switches at once.
   `FrameTimer` steadies the frame time: with vsync on macOS the measured time
   alternates around the display's rate (4 ms, 12 ms, … at 120 Hz), and
   animations advanced by it would move in uneven steps. The average of the
   last six frames is used instead (capped at 0.1 s after a stall; started
   anew after a pause, so that animations do not jump).
   `ImGui::SFML::Update()`, `Viewport::update(elapsed_seconds)`, `AnimatedBasis::update(elapsed_seconds)`
   and `Parameters::animate(elapsed_seconds)`; `Parameters::sync_with_graphs()` hands the values to the
   graphs (again after the sidebar, which may change a formula or a slider).
3. `Scene::update()`, then find the basis vector tip, the intersection or the
   curve point under the cursor.
4. Build the UI (`Sidebar::draw`, `ThemeSwitch::draw`, `ui::draw_hover_label`).
5. Render the plot with SFML, then the ImGui interface on top.

### Desktop integration

- `Assets` finds the fonts relative to the executable (`platform::executable_directory`): `../Resources/assets`
  (macOS bundle), `assets/` next to it (Windows, build tree),
  `../share/xplot/assets` (Linux install), then the working
  directory and the source tree.
- `main.cpp` reports startup failures with `platform::show_fatal_error` — a native dialog
  (`NSAlert` on macOS, `MessageBox` on Windows, stderr on Linux), since a
  desktop app has no visible console.
- `src/CMakeLists.txt` turns the executable into an `.app` bundle on macOS
  (Info.plist, icon, assets, ad-hoc signature) and a GUI-subsystem `.exe` with
  an icon and version resource on Windows. It writes the executable's path to
  `build/app-path.txt` for `scripts/run.sh`.
- The macOS icon follows the system's icon style (default, dark, clear, tinted;
  macOS 26 and newer). `packaging/make_icons.py` writes its layers and colors to
  `AppIcon.icon` and compiles them into `Assets.car`, which also holds plain
  images for older systems. Both are committed, so building the app does not need
  Xcode's `actool`. `AppIcon.icns` is the fallback.
- `cmake/Packaging.cmake` holds the install layout per platform and the CPack
  installers: DMG (macOS); NSIS installer + ZIP with the MSVC runtime
  app-local (Windows); DEB, RPM and a self-extracting `.run` (Linux).
- The `.run` installer is built by CPack's External generator:
  `packaging/linux/MakeRunInstaller.cmake` appends a `tar.gz` of the staged
  install tree to `packaging/linux/installer.sh.in`, a POSIX shell script that
  extracts it into the prefix, records the installed files and installs an
  uninstaller.
- `packaging/package.sh` (macOS/Linux) and `packaging/package.ps1` (Windows,
  via winget; `package.bat` runs it on double-click) install the toolchain and
  run CPack. They share `scripts/common.sh` with `scripts/run.sh`, `test.sh`
  and `docs.sh`.

## Tests

`tests/` contains GoogleTest suites for every module. `UiTests` runs the
widgets on a headless ImGui context (no window, no renderer): `Style` always
leaves ImGui's style stacks as it found them, every widget is drawn exactly
once whether or not its result is read, and simulated clicks reach buttons and
segmented controls. `FrameScheduler`, `FrameTimer` and `platform::fit_to_screen` take times
and sizes as arguments, so they are tested without a window or waiting. Each `TEST` is
registered with CTest through `gtest_discover_tests`, so `ctest` lists and runs
them individually.

## How to add…

- **A new function** — `define_constants_and_functions()` in `math/Expression.cpp`, optionally
  a glyph in `format_function_name()` in `math/Formatter.cpp`, and a line in the help
  table `syntax` in `ui/sidebar/SyntaxHelp.cpp`.
- **A new constant** — the same places plus `math::is_constant()` in
  `math/Tokenizer.cpp`, so implicit multiplication (`2c`) works.
- **An animation** — a state advanced by the frame's dt and an `is_animating()`,
  added to `Application::choose_pace()`; otherwise it stops a second after the last input.
- **Something sized in pixels** — in the interface, `to_pixels()` is enough. Anything
  that stores the scale gets a `set_pixel_scale()` called from
  `Application::apply_pixel_scale()`.
- **An OS feature** — `platform/Feature.hpp` and one source file per OS, listed in
  `src/CMakeLists.txt`.
- **A patch to a library** — a script in `cmake/patches/` that calls
  `gc_patch_file()`, added to the library's `PATCH_COMMAND` in
  `cmake/Dependencies.cmake`.
- **A palette color** — `plot::graph_colors` in `plot/Palette.hpp`.
