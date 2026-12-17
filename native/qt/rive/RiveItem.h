#pragma once
#include <QElapsedTimer>
#include <QImage>
#include <QQuickPaintedItem>
#include <QTimer>
#include <memory>

namespace rnqnx::views {
class RiveItem final : public QQuickPaintedItem {
  Q_OBJECT
 public:
  explicit RiveItem(QQuickItem* parent = nullptr);
  ~RiveItem() override;
  void configure(QString source, QString artboard, QString animation,
                 QString machine, QString inputs, bool paused);
  void fire(const QString& name, int sequence);
  void paint(QPainter*) override;
  void advance(float seconds);
  const QImage& frame() const { return image_; }
 Q_SIGNALS:
  void ready(QString scene);
  void failed(QString reason);

 protected:
  void geometryChange(const QRectF&, const QRectF&) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void mouseUngrabEvent() override;

 private:
  struct Model;
  std::unique_ptr<Model> model_;
  QImage image_;
  QTimer timer_;
  QElapsedTimer elapsed_;
  QStringList key_;
  QString inputs_;
  bool paused_ = true;
  void syncTimer();
  void pointer(QMouseEvent*, int phase);
  void reject(QString reason);
};
}  // namespace rnqnx::views
