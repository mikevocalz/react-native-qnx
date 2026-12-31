#include "react-native-qnx/embed/ReactRoot.h"
#include "react-native-qnx/embed/rnqnx_embed.h"
#include "react-native-qnx/embed/rnqnx_embed_host.h"

#include "host/HostTable.h"
#include "host/RootHostServices.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QQmlEngine>
#include <QQuickItem>
#include <QThread>

#include <cstdio>
#include <exception>
#include <memory>
#include <variant>

struct rnqnx_embed_root {
  std::unique_ptr<rnqnx::embed::ReactRoot> root;
};

namespace {

/// Not MountErrorCodes: an argument the C++ API cannot receive, and an
/// exception that escaped it.
constexpr int kArgumentError = 6;
constexpr int kInternalError = 7;

void writeError(char* buffer, size_t length, int code, const QString& message) {
  if (buffer == nullptr || length == 0) return;
  std::snprintf(buffer, length, "%d: %s", code, message.toUtf8().constData());
}

}  // namespace

extern "C" {

uint32_t rnqnx_embed_abi_version(void) {
  return RNQNX_EMBED_ABI_VERSION;
}

rnqnx_embed_root* rnqnx_embed_create(void* parent_item, const char* bundle_path,
                                     const char* component, const char* initial_props_json,
                                     char* err_buf, size_t err_len) {
  try {
    if (parent_item == nullptr || bundle_path == nullptr || component == nullptr) {
      writeError(err_buf, err_len, kArgumentError,
                 QStringLiteral("parent_item, bundle_path and component must not be NULL"));
      return nullptr;
    }
    auto* parent = static_cast<QQuickItem*>(parent_item);
    QQmlEngine* engine = qmlEngine(parent);
    if (engine == nullptr) {
      writeError(err_buf, err_len, kArgumentError,
                 QStringLiteral("parent_item has no QML engine; create it from QML or give it "
                                "a context with QQmlEngine::setContextForObject"));
      return nullptr;
    }
    rnqnx::embed::MountOptions options;
    options.bundlePath = QString::fromUtf8(bundle_path);
    options.componentName = QString::fromUtf8(component);
    if (initial_props_json != nullptr && initial_props_json[0] != '\0') {
      QJsonParseError parseError{};
      const auto document = QJsonDocument::fromJson(QByteArray(initial_props_json), &parseError);
      if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        writeError(err_buf, err_len, kArgumentError,
                   parseError.error != QJsonParseError::NoError
                       ? QStringLiteral("initial_props_json: %1 at offset %2")
                             .arg(parseError.errorString())
                             .arg(parseError.offset)
                       : QStringLiteral("initial_props_json must be a JSON object"));
        return nullptr;
      }
      options.initialProps = document.object();
    }
    auto result = rnqnx::embed::ReactRoot::mount(*parent, *engine, options);
    if (auto* error = std::get_if<rnqnx::embed::MountError>(&result)) {
      writeError(err_buf, err_len, static_cast<int>(error->code), error->message);
      return nullptr;
    }
    return new rnqnx_embed_root{std::move(std::get<std::unique_ptr<rnqnx::embed::ReactRoot>>(result))};
  } catch (const std::exception& exception) {
    writeError(err_buf, err_len, kInternalError,
               QStringLiteral("unexpected exception: %1").arg(QString::fromUtf8(exception.what())));
  } catch (...) {
    writeError(err_buf, err_len, kInternalError, QStringLiteral("unexpected exception"));
  }
  return nullptr;
}

void rnqnx_embed_destroy(rnqnx_embed_root* root) {
  if (root == nullptr) return;
  if (QThread::currentThread() != root->root->item().thread()) {
    qWarning("rnqnx_embed_destroy called off the GUI thread; the root is not destroyed");
    return;
  }
  try {
    delete root;
  } catch (...) {
    qWarning("rnqnx_embed_destroy: unexpected exception");
  }
}

int rnqnx_embed_hardware_back(rnqnx_embed_root* root) {
  if (root == nullptr || QThread::currentThread() != root->root->item().thread()) return -1;
  try {
    return root->root->hardwareBack() ? 1 : 0;
  } catch (const std::exception& exception) {
    qWarning("rnqnx_embed_hardware_back: %s", exception.what());
  } catch (...) {
    qWarning("rnqnx_embed_hardware_back: unexpected exception");
  }
  return 0;
}

int rnqnx_embed_set_host(const rnqnx_embed_host* host) {
  return rnqnx::embedhost::setTable(host) ? 0 : -1;
}

void rnqnx_embed_host_event(uint32_t kind, int64_t a, int64_t b) {
  const QCoreApplication* application = QCoreApplication::instance();
  if (application == nullptr || QThread::currentThread() != application->thread()) {
    qWarning("rnqnx_embed_host_event called off the GUI thread; the event is dropped");
    return;
  }
  try {
    rnqnx::embedhost::RootHostServices::deliverToAll(kind, a, b);
  } catch (const std::exception& exception) {
    qWarning("rnqnx_embed_host_event: %s", exception.what());
  } catch (...) {
    qWarning("rnqnx_embed_host_event: unexpected exception");
  }
}

int rnqnx_embed_input(rnqnx_embed_root* root, uint32_t kind, int32_t value) {
  if (root == nullptr || QThread::currentThread() != root->root->item().thread()) return -1;
  try {
    return root->root->hardwareInput(kind, value) ? 1 : 0;
  } catch (const std::exception& exception) {
    qWarning("rnqnx_embed_input: %s", exception.what());
  } catch (...) {
    qWarning("rnqnx_embed_input: unexpected exception");
  }
  return 0;
}

}  // extern "C"
