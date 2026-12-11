#include "filtered_fractal.h"
#include "julia_fractal.h"

const char* g_vizName = "Julia Zoom";

struct V : FilteredFractal<JuliaFractal> {
    V() {
        cx = -0.516058197142192;
        cy = -0.061208344257147;
        zoomOut = 3.2;
        zoomIn = 0.01;
        period = 240;
    }
    double parameterTime(double) const override { return 60.0; }
    bool detailedColors() const override { return true; }
};

Viz* createViz() { return new V; }
