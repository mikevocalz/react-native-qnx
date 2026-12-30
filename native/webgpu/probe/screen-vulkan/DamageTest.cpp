#include "Damage.h"
#include <cassert>

int main() {
  for (auto size : {VkExtent2D{1, 1}, VkExtent2D{32, 8}, VkExtent2D{240, 282},
                    VkExtent2D{1280, 800}}) {
    int previous[] = {-1, -1, -1};
    for (unsigned tick = 0; tick < 2000; ++tick) {
      auto &old = previous[(tick * 7 + tick / 5) % 3];
      auto [dirty, tile] = movement(size, old, tick);
      auto right = dirty.offset.x + dirty.extent.width;
      assert(right <= size.width && dirty.offset.y + dirty.extent.height <= size.height);
      assert(dirty.offset.x <= tile.offset.x && right >= tile.offset.x + tile.extent.width);
      assert(dirty.offset.y <= tile.offset.y);
      assert(dirty.offset.y + dirty.extent.height >= tile.offset.y + tile.extent.height);
      if (old < 0) {
        assert(dirty.extent.width == size.width && dirty.extent.height == size.height);
      } else {
        assert(dirty.offset.x <= old && right >= old + tile.extent.width);
      }
      old = tile.offset.x;
    }
  }
  assert(movement({240, 282}, 3, 2).dirty.extent.width == 51);
  assert(movement({240, 282}, 999, 2).dirty.extent.width == 240);
}
