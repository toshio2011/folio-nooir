#pragma once

#include "util/StatusBarLayoutModel.h"

class GfxRenderer;

void drawStatusBarLayoutPreview(GfxRenderer& renderer, int x, int y, int width, int height,
                                const status_bar_layout_model::Layout& layout, bool clockAvailable,
                                int highlightedSlot = -1);
