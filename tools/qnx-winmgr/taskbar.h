/* Screen-independent work area, button layout and hit testing. */
#ifndef RNQNX_TASKBAR_H
#define RNQNX_TASKBAR_H

#include <stdbool.h>

#define RNQNX_BAR_HEIGHT 56
#define RNQNX_BAR_PAD 6
#define RNQNX_BAR_MIN_BUTTON 52
#define RNQNX_STRINGIFY_(n) #n
#define RNQNX_STRINGIFY(n) RNQNX_STRINGIFY_(n)
#define RNQNX_BAR_CAPABILITY " bottom=" RNQNX_STRINGIFY(RNQNX_BAR_HEIGHT)

static inline bool rnqnx_bar_fits(int width, int height) {
  return width >= 2 * RNQNX_BAR_MIN_BUTTON + 3 * RNQNX_BAR_PAD && height > RNQNX_BAR_HEIGHT;
}

/* Compare against the remaining space rather than adding untrusted positions
 * and sizes. Applying this twice must never cause a property write loop. */
static inline void rnqnx_fit_window(int width, int height, int size[2], int pos[2]) {
  const int area[] = {width, height};
  if (width <= 0 || height <= 0) return;
  for (int i = 0; i < 2; ++i) {
    if (size[i] <= 0 || size[i] > area[i]) size[i] = area[i];
    if (pos[i] < 0) pos[i] = 0;
    if (pos[i] > area[i] - size[i]) pos[i] = area[i] - size[i];
  }
}

typedef struct {
  int start, count, share, more_x;
} rnqnx_bar_page;

static inline rnqnx_bar_page rnqnx_bar_layout(int width, int apps, int selected) {
  rnqnx_bar_page page = {0, 0, 0, -1};
  int stride = RNQNX_BAR_MIN_BUTTON + RNQNX_BAR_PAD;
  int room = width - RNQNX_BAR_PAD;
  int slots = room / stride;
  if (apps <= 0 || slots < 2) return page;
  if (apps > slots) {
    --slots; /* The last button cycles through pages of running apps. */
    room -= stride;
    page.more_x = room + RNQNX_BAR_PAD;
    if (selected >= 0 && selected < apps) page.start = selected / slots * slots;
  }
  page.count = apps - page.start < slots ? apps - page.start : slots;
  page.share = room / (apps < slots ? apps : slots) - RNQNX_BAR_PAD;
  return page;
}

static inline bool rnqnx_bar_hit(int x, int y, int top, int left, int width) {
  return y >= top && y < top + RNQNX_BAR_HEIGHT && x >= left && x < left + width;
}

#endif
