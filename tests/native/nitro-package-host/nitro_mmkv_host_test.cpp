// react-native-mmkv on the QNX/Marathon build: registration, the platform
// context's per-app directory, a real set/get round trip through the MMKV
// core, and the multi-process refusal. Runs on the host compiler; it is not a
// QNX device run and has no JavaScript engine, so the classes are constructed
// directly in C++ instead of through `new MMKVFactory()`.
#include <HybridMMKVFactory.hpp>
#include <HybridMMKVPlatformContext.hpp>
#include <NitroMmkv/HybridMMKVSpec.hpp>
#include <NitroModules/HybridClassRegistry.hpp>

#include <cstdio>
#include <cstdlib>
#include <ftw.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace rnqnx::nitro::packages {
void registerNitroMmkv();
}

namespace {

using namespace margelo::nitro::mmkv;

int failures = 0;

void check(bool ok, const std::string& what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL %s\n", what.c_str());
    ++failures;
  }
}

// Runs `body` and returns the message of the std::exception it throws, or "" if it returns.
template <typename Body>
std::string thrownMessage(Body&& body) {
  try {
    body();
  } catch (const std::exception& error) {
    return error.what();
  }
  return "";
}

bool startsWith(const std::string& text, const std::string& prefix) {
  return text.rfind(prefix, 0) == 0;
}

bool exists(const std::string& path) {
  struct stat info {};
  return stat(path.c_str(), &info) == 0;
}

Configuration config(const std::string& id, std::optional<Mode> mode = std::nullopt) {
  return Configuration(id, std::nullopt, std::nullopt, std::nullopt, mode, std::nullopt, std::nullopt,
                       std::nullopt);
}

} // namespace

int main() {
  rnqnx::nitro::packages::registerNitroMmkv();
  for (const char* key : {"mmkv.MMKV", "mmkv.MMKVFactory", "mmkv.MMKVPlatformContext"}) {
    check(margelo::nitro::HybridClassRegistry::hasHybridClass(key), std::string("registered ") + key);
  }
  check(HybridMMKVFactorySpec::Class::get()->getMethods().contains("createMMKV"),
        "mmkv.MMKVFactory exposes createMMKV");

  const char* tmp = std::getenv("TMPDIR");
  std::string scratch = std::string(tmp != nullptr && tmp[0] != '\0' ? tmp : "/tmp") + "/rnqnx-mmkv-XXXXXX";
  if (mkdtemp(scratch.data()) == nullptr) {
    std::perror("mkdtemp");
    return 1;
  }
  setenv("RNQNX_DATA_DIR", scratch.c_str(), 1);

  auto context = std::make_shared<HybridMMKVPlatformContext>();
  unsetenv("RNQNX_APP_ID");
  check(startsWith(thrownMessage([&] { context->getBaseDirectory(); }), "mmkv/app-id-unavailable:"),
        "a missing app id rejects with mmkv/app-id-unavailable");
  setenv("RNQNX_APP_ID", "../escape", 1);
  check(startsWith(thrownMessage([&] { context->getBaseDirectory(); }), "mmkv/app-id-unavailable:"),
        "a path-like app id rejects with mmkv/app-id-unavailable");

  setenv("RNQNX_APP_ID", "org.rnqnx.mmkvhost", 1);
  const std::string baseDirectory = context->getBaseDirectory();
  check(baseDirectory == scratch + "/org.rnqnx.mmkvhost/mmkv", "base directory is <data root>/<app id>/mmkv");
  struct stat info {};
  check(stat(baseDirectory.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && (info.st_mode & 0777) == 0700,
        "base directory exists and is owner-only");
  check(!context->getAppGroupDirectory().has_value(), "no App Group directory");

  auto factory = std::make_shared<HybridMMKVFactory>();
  factory->initializeMMKV(baseDirectory);

  auto storage = factory->createMMKV(config("camera-settings"));
  storage->set("flash", std::string("auto"));
  storage->set("zoom", 2.5);
  storage->set("grid", true);
  check(storage->getString("flash") == std::optional<std::string>("auto"), "string round trip");
  check(storage->getNumber("zoom") == std::optional<double>(2.5), "number round trip");
  check(storage->getBoolean("grid") == std::optional<bool>(true), "boolean round trip");
  check(!storage->getString("missing").has_value(), "a missing key reads as undefined");
  check(storage->getAllKeys().size() == 3, "three keys stored");
  check(exists(baseDirectory + "/camera-settings"), "the MMKV file lives in the app's base directory");

  const std::string refused = thrownMessage([&] { factory->createMMKV(config("shared", Mode::MULTI_PROCESS)); });
  check(startsWith(refused, "mmkv/multi-process-unsupported:"),
        "multi-process rejects with mmkv/multi-process-unsupported (got \"" + refused + "\")");
  check(!exists(baseDirectory + "/shared"), "a refused multi-process instance creates no file");

  storage.reset();
  check(factory->deleteMMKV("camera-settings") && !factory->existsMMKV("camera-settings"),
        "deleteMMKV removes the instance");

  nftw(
      scratch.c_str(), [](const char* path, const struct stat*, int, struct FTW*) { return remove(path); }, 16,
      FTW_DEPTH | FTW_PHYS);

  if (failures == 0) {
    std::puts("PASS nitro-package-host: NitroMmkv registered, per-app directory, set/get round trip, "
              "multi-process refused");
  }
  return failures == 0 ? 0 : 1;
}
