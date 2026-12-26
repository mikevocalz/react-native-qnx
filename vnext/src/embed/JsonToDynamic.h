#pragma once

#include <QJsonObject>
#include <folly/dynamic.h>

namespace rnqnx::embed {

/// Converts JSON to the props value React Native's surface takes. Whole
/// numbers up to 2^53 become integers; other numbers stay doubles.
folly::dynamic jsonObjectToDynamic(const QJsonObject& object);

}  // namespace rnqnx::embed
