#include "QtResources.h"
int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  Dispatch queue;
  int count = 0;
  queue.post([&] { ++count; });
  if (count)
    return 1;
  app.processEvents();
  if (count != 1)
    return 2;
  queue.post([&] { ++count; });

  std::atomic_int good{0};
  std::atomic_int denied{0};
  for (int i = 0; i < 16; ++i)
    queue.load("qrc:/rnqnx-skia/sample", [&](QByteArray bytes) {
      if (bytes.startsWith("#pragma once") &&
          app.thread() != QThread::currentThread())
        ++good;
    });
  for (auto uri : {"file:///etc/passwd", "qrc:/rnqnx-skia/../sample",
                   "qrc:/other/sample", "qrc:/rnqnx-skia/missing"})
    queue.load(uri, [&](QByteArray bytes) {
      if (bytes.isEmpty())
        ++denied;
    });
  queue.close();
  queue.close();
  queue.load("qrc:/rnqnx-skia/sample", [&](QByteArray bytes) {
    if (bytes.isEmpty())
      ++denied;
  });
  app.processEvents();
  return count == 1 && good == 16 && denied == 5 ? 0 : 3;
}
