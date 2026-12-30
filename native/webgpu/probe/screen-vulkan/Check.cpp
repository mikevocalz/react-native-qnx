#include "Check.h"
#include <cstdio>
#include <stdexcept>

namespace screenvk {
void check(VkResult rc, const char *operation) {
  if (rc != VK_SUCCESS) {
    std::fprintf(stderr, "%s: VkResult %d\n", operation, int(rc));
    throw std::runtime_error("Vulkan operation failed");
  }
}

void screenCheck(int rc, const char *operation) {
  if (rc) {
    std::perror(operation);
    throw std::runtime_error("Screen operation failed");
  }
}
} // namespace screenvk
