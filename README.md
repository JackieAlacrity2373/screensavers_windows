# Visualizer screensavers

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
restarts. Visualizers without an earlier endpoint use two minutes; Reaction
Diffusion also has a two-minute carousel fallback. The standalone savers retain
their original cycles.

If Desktop Black Hole is present, the carousel captures the virtual desktop
once before its windows appear. This snapshot is shared only in memory with
that visualizer and is not saved or uploaded. Windows previews use a synthetic image.
File Galaxy scans accessible drives when selected, as described below, and
starts a new scan if selected again.
The carousel does not support the `/shot` test mode; individual savers do.

Generated binaries, captures, local editor settings, and common credential
files are ignored by Git. Ignore rules cannot detect personal data inside
other files, so review staged files before publishing. Previously staged or
tracked files remain tracked even after an ignore rule is added.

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

## Phoenix Fractal

The fractal and its view reverse together near the first appearance of dark
interior regions. The animation pauses briefly at that point before retracing
its path.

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

File Galaxy scans accessible drive trees in the background. Each sampled file
becomes one star; directory branches determine the spiral arms and clusters.
Colors represent file size relative to the sampled files on the same drive:
smaller files are warm red-orange, larger ones blue-white, like smaller and
larger main-sequence stars. Equal sizes share a color; if all sizes are equal,
they use the middle color. Stars appear in the middle color while their drive
is still being scanned. Stellar color also depends on age and temperature, so
this is an illustrative mapping, not a rule for every real star.

Names and paths influence the layout, but are never shown or saved, and file
contents are not opened. To limit I/O and memory use, the scan divides limits
of 60,000 files and 50,000 directories among the drives. It skips directory
reparse points, inaccessible locations and entries beyond those limits.
Removable and network drives may be accessed. Diagnostic counts, but not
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

Without that environment variable, the screensaver scans all drive roots.
The same override also applies to the Windows preview and `/shot` mode.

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

