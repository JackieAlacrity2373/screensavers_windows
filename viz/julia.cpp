#include "filtered_fractal.h"
#include "julia_fractal.h"

const char* g_vizName = "Julia Set";
struct V : FilteredFractal<JuliaFractal> {};
Viz* createViz() { return new V; }
