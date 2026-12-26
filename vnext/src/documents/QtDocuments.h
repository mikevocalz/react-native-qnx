#pragma once

#include <QHash>
#include <QList>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QQuickItem>
#include <QString>
#include <functional>

namespace rnqnx::documents {

// Metadata of one local file. Nothing is read from it.
struct LocalFile {
  QString name;
  QString uri;
  QString mimeType;
  bool operator==(const LocalFile&) const = default;
};

// One GUI-thread owner of the file picker and the drop targets. Every method
// runs on the GUI thread; the Nitro adapter reaches it through
// QtDocumentServices, which queues each call. Never reads file contents.
class QtDocuments final : public QObject {
  Q_OBJECT
 public:
  using Resolve = std::function<QQuickItem*(int tag)>;
  // kind is "picked" or "error" for a pick request, and "enter", "leave",
  // "drop" or "error" for a drop target.
  using Deliver = std::function<void(int id, const QString& kind, const QString& message,
                                     const QList<LocalFile>& files)>;
  // `root` is the React surface's root item, in a window. The picker's input
  // shield covers it, not the whole window.
  QtDocuments(QQmlEngine& engine, QQuickItem& root, Resolve resolve);
  ~QtDocuments() override;

  // Replaces the receiver of every result. Unset, results are dropped.
  void setDeliver(Deliver deliver) { deliver_ = std::move(deliver); }
  void pick(int id, bool multiple);
  void cancelPick(int id);
  void attach(int id, int tag);
  void detach(int id);
  // Closes the picker and removes every drop target (the JS runtime is gone).
  void reset();

  QQuickItem& inputShield() { return shield_; }
  static QList<LocalFile> localFiles(const QList<QUrl>& urls);
  // Each attach parents a QQuickItem to a React view. Cap them so a script
  // that never detaches cannot grow the GUI tree without bound.
  static constexpr qsizetype kMaxDropTargets = 64;

 private Q_SLOTS:
  void accept();
  void reject();

 private:
  void send(int id, const QString& kind, const QList<LocalFile>& files = {},
            const QString& message = {});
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
