#include "frosted_tiles.h"

const char* g_vizName = "Penrose Tiling";

Viz* createViz() { return new FrostedTiles(false); }
