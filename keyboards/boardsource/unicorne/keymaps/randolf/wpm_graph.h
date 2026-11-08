#pragma once
#include <stdint.h>
// Scrolling WPM graph for the top of the left screen (upright view, 32 wide x 128 tall).
#define WPM_GRAPH_TOP 4      // first row of the graph area
#define WPM_GRAPH_H 28       // graph height in pixels
#define WPM_GRAPH_LEFT 8     // lines up with the title and mod icons (cols 8-30)
#define WPM_GRAPH_W 23       // one column per sample
#define WPM_GRAPH_MAX 120    // WPM at the top of the graph
void wpm_graph_push(uint8_t wpm);   // add a sample (oled_user.c calls this every WPM_SAMPLE_MS)
void wpm_graph_draw(uint8_t *buf);  // draw into a 512-byte raw OLED buffer
