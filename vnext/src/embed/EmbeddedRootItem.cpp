#include "EmbeddedRootItem.h"

namespace rnqnx::embed {

std::unique_ptr<QQuickItem> makeRootItem() {
  return std::make_unique<QQuickItem>();
}

}  // namespace rnqnx::embed
