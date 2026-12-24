#pragma once

#include <jsi/jsi.h>

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <memory>

class QFile;

namespace rnqnx::runtime {

/// A JSI buffer over a file, for handing a bundle to `QtReactHost::evaluate`
/// without copying it into a `std::string` first.
///
/// The file is mapped read-only with `QFile::map` and the descriptor is closed;
/// the mapping lives as long as the buffer. Hermes runs bytecode (`.hbc`)
/// straight from the mapping, so pages are read on demand and never copied.
/// For JavaScript source Hermes makes its own zero-terminated copy before
/// compiling (`ensureZeroTerminated` in Hermes's `API/hermes/hermes.cpp`), so
/// a mapped source bundle saves the host's copies (`readAll` and
/// `toStdString`), not that one.
///
/// When a file cannot be mapped (some special or virtual files), its contents
/// are read into memory instead; `isMapped()` says which happened. An empty
/// file gives an empty buffer.
///
/// The buffer may be released on any thread. The `QFile` it keeps for the
/// mapping is closed and never processes events.
class QtMappedFileBuffer final : public facebook::jsi::Buffer {
 public:
  /// Opens and maps `path`. Returns null and sets `error` (when given) if the
  /// file cannot be opened or read.
  static std::shared_ptr<const QtMappedFileBuffer> open(const QString& path,
                                                         QString* error = nullptr);

  ~QtMappedFileBuffer() override;

  QtMappedFileBuffer(const QtMappedFileBuffer&) = delete;
  QtMappedFileBuffer& operator=(const QtMappedFileBuffer&) = delete;

  size_t size() const override;
  const uint8_t* data() const override;

  /// True when the bytes are the file's mapping, false when they were read.
  bool isMapped() const noexcept { return file_ != nullptr; }

 private:
  struct Mapped {
    std::unique_ptr<QFile> file;
    const uint8_t* data;
    std::size_t size;
  };
  explicit QtMappedFileBuffer(Mapped mapped);
  explicit QtMappedFileBuffer(QByteArray contents);

  std::unique_ptr<QFile> file_;
  QByteArray contents_;
  const uint8_t* data_{nullptr};
  std::size_t size_{0};
};

}  // namespace rnqnx::runtime
