#include "QtDocuments.h"

#include <QDragEnterEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QMimeDatabase>
#include <QQmlComponent>
#include <QQuickItem>
#include <QUrl>
#include <utility>

namespace rnqnx::documents {
namespace {
class DropTarget final : public QQuickItem {
 public:
  using Notify = std::function<void(const QString&, const QJsonArray&)>;
  DropTarget(QQuickItem* owner, Notify notify) : QQuickItem(owner), notify_(std::move(notify)) {
    setFlag(ItemAcceptsDrops);
    // Drag and drop reach this item through Qt; presses must still reach the
    // React views under it, so QtTouchDispatcher's hit test skips it.
    setProperty("rnqnxInputTransparent", true);
    setSize(owner->size());
    connect(owner, &QQuickItem::widthChanged, this, [this, owner] { setWidth(owner->width()); });
    connect(owner, &QQuickItem::heightChanged, this, [this, owner] { setHeight(owner->height()); });
  }

 protected:
  void dragEnterEvent(QDragEnterEvent* event) override {
    if (!canCopy(event)) return;
    event->setDropAction(Qt::CopyAction);
    event->accept();
    notify_(QStringLiteral("enter"), {});
  }
  void dragMoveEvent(QDragMoveEvent* event) override {
    if (event->possibleActions().testFlag(Qt::CopyAction)) {
      event->setDropAction(Qt::CopyAction);
      event->accept();
    }
  }
  void dragLeaveEvent(QDragLeaveEvent*) override { notify_(QStringLiteral("leave"), {}); }
  void dropEvent(QDropEvent* event) override {
    if (!canCopy(event)) {
      notify_(QStringLiteral("leave"), {});
      return;
    }
    event->setDropAction(Qt::CopyAction);
    event->accept();
    notify_(QStringLiteral("drop"), QtDocuments::localFiles(event->mimeData()->urls()));
  }

 private:
  static bool canCopy(QDropEvent* event) {
    return event->possibleActions().testFlag(Qt::CopyAction) && event->mimeData() &&
        !QtDocuments::localFiles(event->mimeData()->urls()).isEmpty();
  }
  Notify notify_;
};
} // namespace

QtDocuments::QtDocuments(QQmlEngine& engine, QQuickWindow& window, Resolve resolve, Deliver deliver)
    : engine_(engine), window_(window), shield_(window.contentItem()), resolve_(std::move(resolve)), deliver_(std::move(deliver)) {
  shield_.setVisible(false);
  const auto resize = [this] { shield_.setSize(window_.contentItem()->size()); };
  resize();
  connect(&window, &QWindow::widthChanged, this, resize);
  connect(&window, &QWindow::heightChanged, this, resize);
}

QtDocuments::~QtDocuments() {
  closePicker();
  const auto targets = std::exchange(targets_, {});
  for (const auto& target : targets) delete target.data();
}

QJsonArray QtDocuments::localFiles(const QList<QUrl>& urls) {
  QJsonArray files;
  if (urls.size() > 128) return files;
  QMimeDatabase db;
  for (const auto& url : urls) {
    if (!url.isValid() || !url.isLocalFile() || !url.authority().isEmpty() ||
        !url.path().startsWith('/') || url.fileName().isEmpty() || url.path().contains(QChar::Null) ||
        url.hasQuery() || url.hasFragment() || url.toEncoded().size() > 4096) continue;
    files.append(QJsonObject{{"name", url.fileName()}, {"uri", url.toString(QUrl::FullyEncoded)},
        {"mimeType", db.mimeTypeForFile(url.fileName(), QMimeDatabase::MatchExtension).name()}});
  }
  return files;
}

void QtDocuments::send(int id, const QString& kind, const QJsonArray& files, const QString& message) {
  deliver_(QJsonDocument(QJsonObject{{"id", id}, {"kind", kind}, {"files", files},
      {"message", message}}).toJson(QJsonDocument::Compact));
}

void QtDocuments::closePicker() {
  pending_ = 0;
  shield_.setVisible(false);
  if (!picker_) return;
  QObject* object = picker_.data();
  picker_.clear();
  object->disconnect(this);
  object->setProperty("visible", false);
  object->deleteLater();
}

void QtDocuments::accept() {
  if (!picker_ || sender() != picker_) return;
  const auto urls = picker_->property("selectedFiles").value<QList<QUrl>>();
  const int id = pending_;
  closePicker();
  const auto files = localFiles(urls);
  if (files.isEmpty()) send(id, "error", {}, "Select up to 128 local files");
  else send(id, "picked", files);
}

void QtDocuments::reject() {
  if (!picker_ || sender() != picker_) return;
  const int id = pending_;
  closePicker();
  send(id, "picked");
}

void QtDocuments::command(const QString& operation, int id, int tag, bool multiple) {
  if (operation == "cancel") {
    if (pending_ == id) closePicker();
    return;
  }
  if (operation == "detach") {
    delete targets_.take(id).data();
    return;
  }
  if (operation == "attach") {
    auto* item = resolve_(tag);
    if (!item || item->window() != &window_ || targets_.contains(id) ||
        targets_.size() >= kMaxDropTargets) {
      send(id, "error", {}, "Drop target is unavailable");
      return;
    }
    auto* target = new DropTarget(item, [this, id](const QString& kind, const QJsonArray& files) {
      if (!pending_) send(id, kind, files);
    });
    targets_.insert(id, target);
    connect(target, &QObject::destroyed, this, [this, id] { targets_.remove(id); });
    return;
  }
  if (operation != "pick" || pending_) {
    send(id, "error", {}, "Document picker busy or invalid command");
    return;
  }
  QQmlComponent component(&engine_);
  component.setData(R"(
    import QtQuick
    import QtQuick.Dialogs
    FileDialog {
      required property bool many
      fileMode: many ? FileDialog.OpenFiles : FileDialog.OpenFile
      options: FileDialog.DontUseNativeDialog
    }
  )", QUrl());
  if (component.isReady()) {
    picker_ = component.createWithInitialProperties(
        {{"parentWindow", QVariant::fromValue<QWindow*>(&window_)}, {"many", multiple}});
  }
  if (!picker_) {
    send(id, "error", {}, "Qt Quick FileDialog unavailable");
    return;
  }
  picker_->setParent(this);
  pending_ = id;
  shield_.setVisible(true);
  for (int target : targets_.keys()) send(target, "leave");
  connect(picker_, SIGNAL(accepted()), this, SLOT(accept()));
  connect(picker_, SIGNAL(rejected()), this, SLOT(reject()));
  picker_->setProperty("visible", true);
  if (picker_ && !picker_->property("visible").toBool()) {
    closePicker();
    send(id, "error", {}, "File dialog could not open");
  }
}
} // namespace rnqnx::documents
