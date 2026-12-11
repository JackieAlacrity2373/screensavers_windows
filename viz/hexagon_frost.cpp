#include "frosted_tiles.h"

const char* g_vizName = "Hexagon Frost";

Viz* createViz() { return new FrostedTiles(true); }
