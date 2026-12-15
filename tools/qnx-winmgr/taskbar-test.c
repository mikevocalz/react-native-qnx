#include "taskbar.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  assert(!rnqnx_bar_fits(100, 480));
  assert(!rnqnx_bar_fits(640, 56));
  assert(rnqnx_bar_fits(640, 480));
  assert(!strcmp(RNQNX_BAR_CAPABILITY, " bottom=56"));
  const int work = 480 - RNQNX_BAR_HEIGHT;
  int size[] = {1280, 800}, pos[] = {INT_MAX, INT_MIN};
  rnqnx_fit_window(640, work, size, pos);
  assert(size[0] == 640 && size[1] == 424 && !pos[0] && !pos[1]);
  size[0] = 480;
  size[1] = 300;
  pos[0] = 500;
  pos[1] = 300;
  rnqnx_fit_window(640, work, size, pos);
  assert(size[0] == 480 && size[1] == 300 && pos[0] == 160 && pos[1] == 124);
  rnqnx_fit_window(1920, 1080 - RNQNX_BAR_HEIGHT, size, pos);
  assert(size[0] == 480 && size[1] == 300 && pos[0] == 160 && pos[1] == 124);
  size[0] = size[1] = 0;
  rnqnx_fit_window(640, work, size, pos);
  assert(size[0] == 640 && size[1] == 424 && !pos[0] && !pos[1]);
  assert(!rnqnx_bar_hit(6, 423, work, 6, 100));
  assert(rnqnx_bar_hit(6, 424, work, 6, 100));
  assert(rnqnx_bar_hit(105, 479, work, 6, 100));
  assert(!rnqnx_bar_hit(106, 470, work, 6, 100));
  assert(!rnqnx_bar_hit(52, 480, work, 6, 100));

  /* Every group remains reachable and no icon can overrun its buffer. */
  for (int width = 122; width <= 1920; ++width) {
    for (int n = 1; n <= 64; ++n) {
      int selected = 0;
      while (selected < n) {
        rnqnx_bar_page page = rnqnx_bar_layout(width, n, selected);
        assert(page.start == selected && page.count > 0 && page.start + page.count <= n);
        assert(page.share >= RNQNX_BAR_MIN_BUTTON);
        int end = RNQNX_BAR_PAD + page.count * (page.share + RNQNX_BAR_PAD);
        assert(end <= width);
        if (page.count < n) {
          assert(end <= page.more_x);
          assert(page.more_x + RNQNX_BAR_MIN_BUTTON <= width - RNQNX_BAR_PAD);
        } else {
          assert(page.more_x == -1);
        }
        selected += page.count;
      }
      assert(rnqnx_bar_layout(width, n, selected).start == 0);
    }
  }
  puts("taskbar: ok (640x424 work area, bottom hits, 1-64 groups, widths 122-1920)");
  return 0;
}
