#pragma once

#include <QHash>
#include <QJsonArray>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QQuickItem>
#include <functional>

namespace rnqnx::documents {

// One GUI-thread owner per React host. Never read file contents on this thread.
class QtDocuments final : public QObject {
  Q_OBJECT
 public:
  using Resolve = std::function<QQuickItem*(int)>;
  using Deliver = std::function<void(const QByteArray&)>;
  QtDocuments(QQmlEngine& engine, QQuickWindow& window, Resolve resolve, Deliver deliver);
  ~QtDocuments() override;
  void command(const QString& operation, int id, int tag, bool multiple);
  QQuickItem& inputShield() { return shield_; }
  static QJsonArray localFiles(const QList<QUrl>& urls);
  // Each attach parents a QQuickItem to a React view. Cap them so a script
  // that never detaches cannot grow the GUI tree without bound.
  static constexpr qsizetype kMaxDropTargets = 64;

 private Q_SLOTS:
  void accept();
  void reject();

 private:
  void send(int id, const QString& kind, const QJsonArray& files = {}, const QString& message = {});
  void closePicker();
  QQmlEngine& engine_;
  QQuickWindow& window_;
  QQuickItem shield_;
  Resolve resolve_;
  Deliver deliver_;
  QHash<int, QPointer<QQuickItem>> targets_;
  QPointer<QObject> picker_;
  int pending_{0};
};
} // namespace rnqnx::documents
