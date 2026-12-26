// Links the installed library through its CMake package and touches both
// APIs: the C entry point and the C++ ReactRoot (refusing an empty bundle
// path needs no window or bundle).
#include <react-native-qnx/embed/ReactRoot.h>
#include <react-native-qnx/embed/rnqnx_embed.h>

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>

#include <cstdio>
#include <variant>

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  if (rnqnx_embed_abi_version() != RNQNX_EMBED_ABI_VERSION) {
    std::printf("FAIL ABI version %u\n", rnqnx_embed_abi_version());
    return 1;
  }
  QQmlEngine engine;
  QQuickItem parent;
  const auto result = rnqnx::embed::ReactRoot::mount(parent, engine, {});
  const auto* error = std::get_if<rnqnx::embed::MountError>(&result);
  if (error == nullptr || error->code != rnqnx::embed::MountErrorCode::InvalidArgument) {
    std::printf("FAIL an empty bundle path was not refused\n");
    return 1;
  }
  std::printf("RNQNX_EMBED_CONSUMER_OK abi=%u refused=\"%s\"\n", rnqnx_embed_abi_version(),
              qPrintable(error->message));
  return 0;
}
