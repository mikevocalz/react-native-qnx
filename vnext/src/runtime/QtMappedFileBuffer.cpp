#include "react-native-qnx/runtime/QtMappedFileBuffer.h"

#include <QFile>

#include <utility>

namespace rnqnx::runtime {

std::shared_ptr<const QtMappedFileBuffer> QtMappedFileBuffer::open(const QString& path,
                                                                    QString* error) {
  auto file = std::make_unique<QFile>(path);
  if (!file->open(QIODevice::ReadOnly)) {
    if (error != nullptr) *error = file->errorString();
    return nullptr;
  }
  const qint64 size = file->size();
  if (size > 0) {
    if (uchar* mapped = file->map(0, size)) {
      // A mapping outlives the descriptor; it ends when the QFile is destroyed.
      file->close();
      return std::shared_ptr<const QtMappedFileBuffer>(new QtMappedFileBuffer(
          Mapped{std::move(file), mapped, static_cast<std::size_t>(size)}));
    }
  }
  // Not mappable (or empty): read it. readAll also covers files whose size()
  // is not known in advance.
  QByteArray contents = file->readAll();
  if (file->error() != QFileDevice::NoError) {
    if (error != nullptr) *error = file->errorString();
    return nullptr;
  }
  return std::shared_ptr<const QtMappedFileBuffer>(new QtMappedFileBuffer(std::move(contents)));
}

QtMappedFileBuffer::QtMappedFileBuffer(Mapped mapped)
    : file_(std::move(mapped.file)), data_(mapped.data), size_(mapped.size) {}

QtMappedFileBuffer::QtMappedFileBuffer(QByteArray contents)
    : contents_(std::move(contents)),
      data_(reinterpret_cast<const uint8_t*>(contents_.constData())),
      size_(static_cast<std::size_t>(contents_.size())) {}

QtMappedFileBuffer::~QtMappedFileBuffer() = default;

size_t QtMappedFileBuffer::size() const {
  return size_;
}

const uint8_t* QtMappedFileBuffer::data() const {
  return data_;
}

}  // namespace rnqnx::runtime
