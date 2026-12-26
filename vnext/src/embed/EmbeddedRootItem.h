#pragma once

#include <QQuickItem>

#include <memory>

namespace rnqnx::embed {

/// The item a ReactRoot mounts its surface into.
std::unique_ptr<QQuickItem> makeRootItem();

}  // namespace rnqnx::embed
