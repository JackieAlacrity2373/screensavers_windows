# Visualizer screensavers

A collection of animated mathematical, cosmic and liquid visualizers for
Windows, rendered with OpenGL 4.5.

## Gallery

These are still frames from the screensavers; the real visualizations animate.
The Desktop Black Hole and tile-frost previews use a synthetic desktop, and
File Galaxy uses the included sample file tree.

| | | |
|---|---|---|
| ![Liquid simulation](docs/previews/liquid.jpg)<br>[Liquid](#liquid) | ![Mandelbrot zoom](docs/previews/mandelbrot.jpg)<br>[Mandelbrot Zoom](#mandelbrot-zoom) | ![Julia set](docs/previews/julia.jpg)<br>[Julia Set](#julia-set) |
| ![Julia zoom](docs/previews/julia_zoom.jpg)<br>[Julia Zoom](#julia-zoom) | ![Multibrot fractal](docs/previews/multibrot.jpg)<br>[Multibrot Morph](#multibrot-morph) | ![Newton fractal](docs/previews/nova.jpg)<br>[Nova Newton Fractal](#nova-newton-fractal) |
| ![Phoenix fractal](docs/previews/phoenix.jpg)<br>[Phoenix Fractal](#phoenix-fractal) | ![Strange attractor](docs/previews/attractor.jpg)<br>[Strange Attractor](#strange-attractor) | ![Prime spirals](docs/previews/prime_spiral.jpg)<br>[Prime Spirals](#prime-spirals) |
| ![Aurora curtains](docs/previews/aurora.jpg)<br>[Aurora Curtains](#aurora-curtains) | ![Gravitational dance](docs/previews/gravitational_dance.jpg)<br>[Gravitational Dance](#gravitational-dance) | ![Three body simulation](docs/previews/three_body.jpg)<br>[Three Body](#three-body) |
| ![Crystal bloom](docs/previews/crystal_bloom.jpg)<br>[Crystal Bloom](#crystal-bloom) | ![File galaxy](docs/previews/galaxy.jpg)<br>[File Galaxy](#file-galaxy) | ![Desktop black hole with a synthetic desktop](docs/previews/blackhole.jpg)<br>[Desktop Black Hole](#desktop-black-hole) |
| ![Rule 90](docs/previews/rule90.jpg)<br>[Rule 90](#rule-90) | ![Rule 90 pyramid](docs/previews/rule90_pyramid.jpg)<br>[Rule 90 Pyramid](#rule-90-pyramid) | ![Rule 110](docs/previews/rule110.jpg)<br>[Rule 110](#rule-110) |
| ![Conway's Game of Life](docs/previews/life.jpg)<br>[Conway's Game of Life](#conways-game-of-life) | ![Cyclic automata](docs/previews/cyclic_automata.jpg)<br>[Cyclic Automata](#cyclic-automata) | ![Lenia](docs/previews/lenia.jpg)<br>[Lenia](#lenia) |
| ![Reaction diffusion](docs/previews/reactiondiffusion.jpg)<br>[Reaction Diffusion](#reaction-diffusion) | ![Wave interference](docs/previews/wave_interference.jpg)<br>[Wave Interference](#wave-interference) | ![Double-pendulum control arms over a reactor pool](docs/previews/pendulum_pool.jpg)<br>[Reactor Pendulums](#reactor-pendulums) |
| ![Penrose tiles frosting a synthetic desktop](docs/previews/penrose.jpg)<br>[Penrose Tiling](#penrose-tiling) | ![Hexagonal tiles frosting a synthetic desktop](docs/previews/hexagon_frost.jpg)<br>[Hexagon Frost](#hexagon-frost) | |

Use [Visualizer Carousel](#visualizer-carousel) to cycle through them.

## Build and install

Run `.\build.ps1` with MinGW GCC on the PATH. The independent
`.scr` files are written to `build`. Right-click a screensaver and choose
**Install**; reinstall it after rebuilding. Each screensaver also supports
`/w` for a windowed test and `/p <window-handle>` for the Windows preview.

## Visualizer Carousel

Install `carousel.scr` to cycle through the other `.scr` files in the same
directory. Keep those files together and rebuild all of them after updating.
Monitors start at different visualizers when enough are available and advance
independently.
Left and right arrows move every monitor backward or forward. Escape closes
the carousel, including in windowed and preview modes; other keys and mouse
movement exit the fullscreen screensaver.

The carousel advances at the zoom reversal for Julia, Julia Zoom, Mandelbrot
and Prime Spirals, after Phoenix's turnaround pause, or when Rule 90, Rule 110,
Life or Lenia restart. Reaction Diffusion can also advance when it settles and
restarts. Penrose Tiling and Hexagon Frost advance 60 seconds after they start.
Visualizers without an earlier endpoint use two minutes; Reaction
Diffusion also has a two-minute carousel fallback. The standalone savers retain
their original cycles.

If Desktop Black Hole, Penrose Tiling or Hexagon Frost is present, the carousel
captures the virtual desktop once before its windows appear. This snapshot is
shared only in memory with those visualizers and is not saved or uploaded.
Windows previews use a synthetic image.
File Galaxy loads its locally generated drive indexes when selected, as described
below; refreshing the indexes is a separate manual step.
The carousel does not support the `/shot` test mode; individual savers do.

Generated binaries, captures outside the curated preview gallery, local editor
settings, and common credential files are ignored by Git. Ignore rules cannot detect personal data inside
other files, so review staged files before publishing. Previously staged or
tracked files remain tracked even after an ignore rule is added.

## Liquid

A particle-and-grid liquid simulation sloshes under a slowly changing gravity
direction. GPU compute shaders model pressure and viscosity and draw a
smooth, colorful liquid surface.

## Wave Interference

Three slowly drifting sources emit circular ripples. Their wave heights add
together, creating moving bands of constructive and destructive interference
in a restrained blue, teal and pale-green palette. This is a stylized wave
visualization rather than a fluid simulation.

## Penrose Tiling

Colored thin and thick rhombi frost over the desktop from simultaneous side
and diagonal fronts, assembling a nonperiodic Penrose tiling. Straight,
expanding circular and wavy sweeps appear in different directions on different
starts. A finite patch is generated by repeated golden-ratio subdivision. The
finished pattern remains visible until the carousel advances; the standalone
saver keeps it on screen.

Like Desktop Black Hole, this saver captures the virtual desktop once before
its windows appear. The snapshot stays in memory and is not saved or uploaded.
Windows previews and `/shot` mode use a synthetic image.

## Hexagon Frost

The same colorful frosting effect assembles a hexagonal grid using the
different side and diagonal sweep styles. Its desktop capture and privacy
behavior match Penrose Tiling.

## Reactor Pendulums

Three driven double-pendulum control arms swing above a glowing, reactor-inspired
pool. Their lower bobs feel stylized buoyancy and drag when they enter the water,
and impacts disturb a one-dimensional wave surface. The pendulums use coupled
equations of motion; the water and reactor glow are illustrative, not a full
fluid or nuclear simulation.

## Mandelbrot Zoom

The view cycles through five zoom destinations, taking four minutes to zoom in
and back out at each one. It glides to the next destination while zoomed out.
Their endpoints range from `1e-3` to `1e-5`, well above the double-precision
pixel-spacing limit, although points very close to the boundary can still be
numerically sensitive. For smoother rendering, this saver draws at half the
window's width and height and averages nearby colors when enlarging the result.

## Julia Set

The zoom eases in and out over two minutes while the Julia parameter moves
around its own roughly 114-second cycle. Both Julia savers use subdued
highlights to keep bright areas comfortable.

## Julia Zoom

This separate saver freezes the Julia shape at the original animation's
60-second zoom reversal and zooms toward a fixed feature over a four-minute
in-and-out cycle. Its coloring brings out detail at deeper zooms, and it uses
half-resolution rendering and color averaging.

## Multibrot Morph

A Multibrot set changes shape as the exponent in `z → z^p + c` glides
between 2 and 5, with a blue, teal and gold coloring.

## Nova Newton Fractal

A Newton-style fractal changes as a complex relaxation factor moves. Colors
show the root approached by each point and how quickly it converges.

## Phoenix Fractal

The fractal and its view reverse together near the first appearance of dark
interior regions. The animation pauses briefly at that point before retracing
its path.

## Strange Attractor

Millions of points trace a slowly morphing Clifford attractor. A fading GPU
density map reveals its fine, intertwined curves.

## Aurora Curtains

Soft, layered curtains drift across a starry sky. Their colors shift from
green lower down to violet and muted red at higher altitudes.

## Gravitational Dance

Three orbiting centers form an equilateral triangle and pull thousands of
stars into differently spinning clusters and tidal streams. Smaller stars are
warm red-orange and larger ones blue-white. This is a stylized test-particle
simulation: the centers follow prescribed orbits and stars do not exert
gravity on each other.

## Three Body

Three luminous bodies with masses in the ratio 4:2:1 pull on one another.
They start as a close binary with a third body farther out; their paths are
computed by a fixed-step velocity-Verlet simulation and shown as fading trails.
Gravity is softened at very short distances to avoid a singular force, so this
is a stylized simulation rather than an exact model of stellar collisions.
The camera gradually adjusts to keep the bodies in view.

## Prime Spirals

Each glowing point represents a prime `p` at polar coordinates `(p, p)`,
with the angle measured in radians. A slow, rotating zoom reveals the changing
spirals and rays; colors group points by their remainder modulo 44. The saver
computes all primes through two million once per monitor and loops its zoom
every four minutes. This mathematical visualization was inspired by
[3Blue1Brown's prime spirals lesson](https://www.3blue1brown.com/lessons/prime-spirals/).

## Rule 90

A single live cell evolves under Wolfram's elementary cellular automaton
Rule 90: a cell is live in the next generation exactly when its left and
right neighbors differ. The growing pattern displays 256 generations with
empty cells beyond its edges, then fades and restarts. On portrait screens,
the pattern turns sideways to use the available space.

## Rule 90 Pyramid

A rotating square-based pyramid displays the Rule 90 pattern on each of its
four triangular faces. The faces use the same computed generations as Rule 90;
the smaller triangles are a flat pattern on the faces, not separate 3D solids.

## Rule 110

Another elementary automaton grows from a seeded row. Rule 110's neighborhood
table produces interlocking moving structures; the 256-row display fades and
restarts after it fills. Cells outside the row are treated as empty. Rule 90
and Rule 110 share the same elementary-automaton generation code.

## Conway's Game of Life

Glider guns and gliders evolve using Conway's birth and survival rules.
The rectangular grid wraps at its edges and fades back to its initial state
every two minutes.

## Cyclic Automata

Cells have 12 cyclic states. A cell advances when at least one of its eight
neighbors has the next state, producing moving color waves. The grid wraps at
its edges; the simulation advances briefly before the first frame so the
waves are already forming. A softened blue, teal, and violet gradient
interpolates between generations at one generation per second.

## Lenia

A continuous-valued cellular automaton uses a ring-shaped neighborhood kernel
and a smooth growth function to produce soft evolving forms. Its grid wraps
at the edges and fades back to its seeded state every 150 seconds.

## Crystal Bloom

Four-, six- and eightfold crystal branches grow and cool from pale aqua to
blue as they age. Large central blooms alternate with smaller, gently
descending crystals in randomized positions. Successive blooms overlap and
dissolve continuously.

## Reaction Diffusion

The simulation checks its state approximately once per second. It restarts
from the same initial seed and parameter phase only when less than 10% of its
simulation pixels are empty and the animation has settled for 10 consecutive
seconds. A pixel with B concentration below 0.01 is considered empty;
"settled" means the average absolute B change between checks is below 0.008.
There is no timer fallback, so a simulation that does not meet these
conditions keeps running.

## File Galaxy

File Galaxy spaces its spiral arms evenly around the core for the ready local
drives detected when it starts. With two to eight drives, each drive gets one
arm. A single drive is mirrored through the core to create two opposite arms.
Unavailable and network drives do not count; a ready drive with a missing index
leaves its arm empty. More than eight ready local drives require disconnecting
drives before indexing.

Indexes retain stable slots for drive letters C: through J:, while other letters
use remaining slots. Rebuild the affected index if its slot changes.

Build the screensaver and indexer with `.\build.ps1 -Only @('galaxy')`, then
run `.\build\galaxy-index.exe` to scan accessible local drives. Run it again
to refresh the index after files change. Indexing can take substantial time and
disk space; it skips directory reparse points, the index directory itself, and
inaccessible locations. The console reports counts of files, skipped
directories and errors per drive; errors mean that drive's index is incomplete.
The index is replaced one drive at a time after that drive has been scanned.

Each indexed file contributes derived star data; to keep the display responsive,
the screensaver renders at most 7,500 sampled stars per drive, mirrored for a
single drive. Directory branches form clusters. Colors represent file size
relative to the displayed sample on the same drive:
smaller files are warm red-orange, larger ones blue-white, like smaller and
larger main-sequence stars. Equal sizes share a color; if all sizes are equal,
they use the middle color. Stellar color also depends on age and temperature,
so this is an illustrative mapping, not a rule for every real star.

Indexes are stored in `%LOCALAPPDATA%\LiquidVisualizer\.galaxy-index`, outside
the repository. `.galaxy-index` directories are also ignored by Git if placed
inside a checkout. Names and paths affect star positions, but the index contains
only derived positions, sizes and scan counts; file contents are never opened.
The index is not encrypted, and derived data can still reveal information about
your files. The program does not upload it, but local backup or sync software
may copy it. Delete the index directory to remove it. Diagnostic counts, not
paths or names, are sent to the Windows debugger.

The `practice-galaxy` directory contains 960 empty test files. To test only
that tree, run the following in PowerShell from this directory; press Escape
to close the window:

```powershell
$testExe = Join-Path $env:TEMP ("galaxy-" + [guid]::NewGuid() + ".exe")
$previousRoot = $env:LIQUID_GALAXY_ROOT
Copy-Item .\build\galaxy.scr $testExe
try {
    $env:LIQUID_GALAXY_ROOT = (Resolve-Path .\practice-galaxy).Path
    & $testExe /w
} finally {
    $env:LIQUID_GALAXY_ROOT = $previousRoot
    Remove-Item -LiteralPath $testExe
}
```

Without that environment variable, the screensaver loads the local indexes.
The same override also applies to the Windows preview and `/shot` mode; it
scans the specified test tree in memory without saving an index.

## Archived ideas

Burning Ship's source is in `failed ideas` and is no longer included in normal
builds. Any previously built screensaver there is a local, ignored binary. If
an older copy was installed, select a different screensaver in Windows settings.

## Desktop black hole

The black hole captures the virtual desktop once, before the screensaver
windows appear, and renders an animated lens over that snapshot. The image
stays in memory; it is not saved or uploaded. Windows may prevent capture of
protected content. The settings preview and `/shot` test mode use a synthetic
image instead. The circular lens reflects within an invisible three-dimensional
box. It grows and shrinks between 60% and 100% of its maximum size as it
bounces between the near and far sides. A simultaneous hit on two screen
edges flashes white; these natural corner hits can be extremely rare. Its
starting position and direction vary between runs. The lens is a stylized
approximation, not a general-relativity ray tracer.

