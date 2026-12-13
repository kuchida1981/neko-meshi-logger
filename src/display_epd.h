#pragma once

#include "feeding_logic.h"

// Renders the feeding status onto the CoreInk e-ink display with full refresh.
void render_feeding_display(const feeding::DisplayText& text);
