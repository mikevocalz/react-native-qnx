#include "EmbeddedRootItem.h"

#include <QMouseEvent>
#include <QTouchEvent>

namespace rnqnx::embed {
namespace {

/// The item a ReactRoot mounts into, inside a scene it does not own.
///
/// - It clips, so a view laid out past the root's edge is not drawn over the
///   host's scene.
/// - It takes the presses that reach it and does nothing with them. React
///   receives pointer input from the window's event filter (QtTouchDispatcher)
///   before any item does; accepting here only stops the press from falling
///   through to a host item underneath the app.
/// - It is a focus scope, so focus moves inside the app without taking it from
///   the host's focus chain.
class EmbeddedRootItem final : public QQuickItem {
 public:
  EmbeddedRootItem() {
    setClip(true);
    setFlag(ItemIsFocusScope, true);
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptTouchEvents(true);
  }

 protected:
  void mousePressEvent(QMouseEvent* event) override { event->accept(); }
  void mouseMoveEvent(QMouseEvent* event) override { event->accept(); }
  void mouseReleaseEvent(QMouseEvent* event) override { event->accept(); }
  void touchEvent(QTouchEvent* event) override { event->accept(); }
};

}  // namespace

std::unique_ptr<QQuickItem> makeRootItem() {
  return std::make_unique<EmbeddedRootItem>();
}

}  // namespace rnqnx::embed
