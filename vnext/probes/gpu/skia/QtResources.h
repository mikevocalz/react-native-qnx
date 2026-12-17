#pragma once
#include <QCoreApplication>
#include <QFile>
#include <QThread>
#include <QThreadPool>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
namespace {
QByteArray resourceBytes(const std::string &uri) {
  constexpr qint64 limit = 16 * 1024 * 1024;
  if (uri.size() > 1024 || !uri.starts_with("qrc:/rnqnx-skia/") ||
      uri.find("..") != std::string::npos ||
      uri.find_first_not_of(
          "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
          "0123456789:/_-.") != std::string::npos)
    return {};
  QFile file(QString::fromStdString(uri.substr(3)));
  if (!file.open(QIODevice::ReadOnly))
    return {};
  const auto length = file.size();
  if (length <= 0 || length > limit)
    return {};
  auto bytes = file.read(length);
  return bytes.size() == length ? bytes : QByteArray{};
}
class Dispatch {
  std::shared_ptr<std::atomic_bool> alive =
      std::make_shared<std::atomic_bool>(true);
  QThreadPool pool;
  std::mutex mutex;

public:
  Dispatch() {
    if (!QCoreApplication::instance() ||
        QCoreApplication::instance()->thread() != QThread::currentThread())
      throw std::logic_error("Skia initialization needs the Qt owner thread");
    pool.setMaxThreadCount(2);
  }
  void post(std::function<void()> task) {
    if (!task || !alive->load())
      return;
    auto *app = QCoreApplication::instance();
    if (!app || !QMetaObject::invokeMethod(
                    app,
                    [flag = alive, task = std::move(task)] {
                      if (!flag->load())
                        return;
                      try {
                        task();
                      } catch (const std::exception &e) {
                        qCritical("Skia callback: %s", e.what());
                      } catch (...) {
                        qCritical("Unknown Skia callback error");
                      }
                    },
                    Qt::QueuedConnection))
      throw std::runtime_error("Cannot post to the Qt owner");
  }
  void load(std::string uri, std::function<void(QByteArray)> complete) {
    if (!complete)
      throw std::invalid_argument("Missing stream callback");
    std::unique_lock lock(mutex);
    if (!alive->load()) {
      lock.unlock();
      complete({});
      return;
    }
    pool.start([uri = std::move(uri), complete = std::move(complete)] {
      QByteArray data;
      try {
        data = resourceBytes(uri);
      } catch (...) {
        qCritical("Skia resource read failed");
      }
      try {
        complete(std::move(data));
      } catch (...) {
        qCritical("Skia stream callback failed");
      }
    });
  }
  void close() {
    if (!QCoreApplication::instance() ||
        QCoreApplication::instance()->thread() != QThread::currentThread())
      throw std::logic_error("Close Skia from the Qt owner thread");
    {
      std::lock_guard lock(mutex);
      alive->store(false);
    }
    pool.waitForDone();
  }
  ~Dispatch() { alive->store(false); }
};
} // namespace
