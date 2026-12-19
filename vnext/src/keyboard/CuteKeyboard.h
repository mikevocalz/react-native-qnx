#pragma once
#include <QQuickItem>
#include <memory>

class QQmlEngine;
class QQuickWindow;

namespace rnqnx::keyboard {
bool prepare();
std::unique_ptr<QQuickItem> attach(QQmlEngine& engine, QQuickWindow& window);
}  // namespace rnqnx::keyboard
