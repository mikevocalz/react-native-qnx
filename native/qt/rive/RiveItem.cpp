#include "RiveItem.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QQuickWindow>
#include <QRegularExpression>
#include <cmath>
#include <rive/animation/linear_animation_instance.hpp>
#include <rive/animation/state_machine_input_instance.hpp>
#include <rive/animation/state_machine_instance.hpp>
#include <rive/file.hpp>

#include "qpainterrivefactory.h"
#include "qpainterriverenderer.h"

namespace rnqnx::views {
struct RiveItem::Model {
  QPainterRiveFactory factory;
  rive::rcp<rive::File> file;
  std::unique_ptr<rive::ArtboardInstance> board;
  std::unique_ptr<rive::Scene> scene;
  QTransform transform;
  bool pressed = false;
  QString trigger;
  int sequence = 0;
};

RiveItem::RiveItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
  setAcceptedMouseButtons(Qt::LeftButton);
  setClip(true);
  timer_.setInterval(33);
  connect(&timer_, &QTimer::timeout, this, [this] {
    advance(std::min(0.1f, float(elapsed_.restart()) / 1000.0f));
  });
  connect(this, &QQuickItem::visibleChanged, this, &RiveItem::syncTimer);
  connect(this, &QQuickItem::windowChanged, this, &RiveItem::syncTimer);
}
RiveItem::~RiveItem() = default;

void RiveItem::syncTimer() {
  if (model_ && model_->scene && !paused_ && isVisible() && window() &&
      width() > 0 && height() > 0) {
    if (!timer_.isActive()) {
      elapsed_.start();
      timer_.start();
    }
  } else
    timer_.stop();
}

void RiveItem::reject(QString reason) {
  timer_.stop();
  model_.reset();
  image_ = {};
  key_.clear();
  update();
  Q_EMIT failed(reason);
}

void RiveItem::configure(QString source, QString artboard, QString animation,
                         QString machine, QString inputs, bool paused) {
  static const QRegularExpression asset(
      QStringLiteral("^[A-Za-z0-9_-]{1,120}\\.riv\\z"));
  if (!asset.match(source).hasMatch())
    return reject("Expected a bundled .riv filename");
  if (!animation.isEmpty() && !machine.isEmpty())
    return reject("Choose one scene");
  QStringList next{source, artboard, animation, machine};
  const bool reload = next != key_;
  if (reload) {
    QFile resource(":/rnqnx-rive/" + source);
    if (!resource.open(QIODevice::ReadOnly) || resource.size() <= 0 ||
        resource.size() > 8 * 1024 * 1024)
      return reject("Missing or oversized Rive asset");
    const auto bytes = resource.readAll();
    auto m = std::make_unique<Model>();
    m->file =
        rive::File::import({reinterpret_cast<const uint8_t*>(bytes.constData()),
                            size_t(bytes.size())},
                           &m->factory);
    if (!m->file) return reject("Invalid Rive file");
    m->board = artboard.isEmpty()
                   ? m->file->artboardDefault()
                   : m->file->artboardNamed(artboard.toStdString());
    if (!m->board) return reject("Missing artboard");
    if (!machine.isEmpty())
      m->scene = m->board->stateMachineNamed(machine.toStdString());
    else if (!animation.isEmpty())
      m->scene = m->board->animationNamed(animation.toStdString());
    else
      m->scene = m->board->defaultScene();
    if (!m->scene && (!machine.isEmpty() || !animation.isEmpty()))
      return reject("Missing scene");
    model_ = std::move(m);
    key_ = next;
  }
  if (paused && model_->pressed) mouseUngrabEvent();
  paused_ = paused;
  if (reload || inputs_ != inputs) {
    if (inputs.size() > 16384) return reject("Inputs too large");
    const auto doc = QJsonDocument::fromJson(
        inputs.isEmpty() ? QByteArray("{}") : inputs.toUtf8());
    if (!doc.isObject()) return reject("Expected state machine inputs");
    const auto values = doc.object();
    for (auto i = values.begin(); i != values.end(); ++i) {
      auto* scene = model_->scene.get();
      const auto name = i.key().toStdString();
      if (scene && i.value().isBool() && scene->getBool(name))
        scene->getBool(name)->value(i.value().toBool());
      else if (scene && i.value().isDouble() &&
               std::isfinite(float(i.value().toDouble())) &&
               scene->getNumber(name))
        scene->getNumber(name)->value(float(i.value().toDouble()));
      else
        return reject("Unknown or mistyped input: " + i.key());
    }
    inputs_ = inputs;
    advance(0);
  }
  syncTimer();
  if (reload)
    Q_EMIT ready(model_->scene ? QString::fromStdString(model_->scene->name())
                               : QString());
}

void RiveItem::fire(const QString& name, int sequence) {
  if (!model_ || name.isEmpty()) return;
  if (model_->trigger == name && model_->sequence == sequence) return;
  auto* trigger =
      model_->scene ? model_->scene->getTrigger(name.toStdString()) : nullptr;
  if (!trigger) {
    Q_EMIT failed("Unknown trigger: " + name);
    return;
  }
  model_->trigger = name;
  model_->sequence = sequence;
  trigger->fire();
  advance(0);
}

void RiveItem::advance(float seconds) {
  if (!model_ || (paused_ && seconds > 0)) return;
  auto& m = *model_;
  if (m.scene) {
    const bool changed = m.scene->advanceAndApply(seconds);
    if (seconds > 0 && !changed && !image_.isNull()) return;
  } else
    m.board->advance(seconds);
  if (!(width() > 0 && height() > 0 && m.board->width() > 0 &&
        m.board->height() > 0)) {
    image_ = {};
    update();
    return;
  }
  // The GUI thread owns Rive. The render thread only reads the completed image.
  const double ratio = std::min(1.0, 2048.0 / std::max(width(), height()));
  const QSize size(std::max(1, int(width() * ratio)),
                   std::max(1, int(height() * ratio)));
  if (image_.size() != size)
    image_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
  image_.fill(Qt::transparent);
  QPainter painter(&image_);
  painter.setRenderHint(QPainter::Antialiasing);
  const double scale =
      std::min(width() / m.board->width(), height() / m.board->height());
  m.transform =
      QTransform::fromTranslate((width() - m.board->width() * scale) / 2,
                                (height() - m.board->height() * scale) / 2);
  m.transform.scale(scale, scale);
  painter.scale(size.width() / width(), size.height() / height());
  painter.setWorldTransform(m.transform, true);
  QPainterRiveRenderer renderer(&painter);
  if (m.scene)
    m.scene->draw(&renderer);
  else
    m.board->draw(&renderer);
  update();
}

void RiveItem::paint(QPainter* painter) {
  painter->drawImage(boundingRect(), image_);
}
void RiveItem::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickPaintedItem::geometryChange(now, before);
  if (now.size() != before.size()) {
    advance(0);
    syncTimer();
  }
}
void RiveItem::pointer(QMouseEvent* event, int phase) {
  if (!model_ || !model_->scene || paused_ || image_.isNull())
    return event->ignore();
  auto& m = *model_;
  auto point = m.transform.inverted().map(event->position());
  rive::Vec2D p(float(point.x()), float(point.y()));
  if (phase == 0) {
    m.scene->pointerDown(p);
    m.pressed = true;
  } else if (phase == 1)
    m.scene->pointerMove(p);
  else {
    m.scene->pointerUp(p);
    m.pressed = false;
  }
  event->accept();
  advance(0);
}
void RiveItem::mousePressEvent(QMouseEvent* e) { pointer(e, 0); }
void RiveItem::mouseMoveEvent(QMouseEvent* e) { pointer(e, 1); }
void RiveItem::mouseReleaseEvent(QMouseEvent* e) { pointer(e, 2); }
void RiveItem::mouseUngrabEvent() {
  if (model_ && model_->pressed) {
    model_->scene->pointerExit({-1, -1});
    model_->pressed = false;
    advance(0);
  }
}
}  // namespace rnqnx::views
