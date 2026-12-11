#include "julia_fractal.h"

const char* g_vizName = "Julia Set";
struct V : JuliaFractal {};
Viz* createViz() { return new V; }
