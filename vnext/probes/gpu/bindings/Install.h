#pragma once

#include <ReactCommon/TurboModule.h>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>

namespace rnqnx::gpu {
using Invoker = std::shared_ptr<facebook::react::CallInvoker>;
using Manager = std::shared_ptr<void>;
using Start = std::function<Manager(facebook::jsi::Runtime &, Invoker)>;
Manager startWebGPU(facebook::jsi::Runtime &, Invoker);
Manager startSkia(facebook::jsi::Runtime &, Invoker, float density);

// These are the two upstream install() contracts. The managers own their
// JSI bindings for exactly one host generation, including in development.
struct Session {
  Manager webgpu, skia;
  bool closed = false;
  void close() {
    closed = true;
    skia.reset();
    webgpu.reset();
  }
};

class Installer final : public facebook::react::TurboModule {
public:
  Installer(const std::string &name, Invoker invoker,
            std::shared_ptr<Session> session, Manager Session::*slot,
            Start start)
      : TurboModule(name, std::move(invoker)), session_(std::move(session)),
        slot_(slot), start_(std::move(start)) {
    methodMap_["install"] = {0, install};
  }

private:
  static facebook::jsi::Value install(facebook::jsi::Runtime &rt,
                                      TurboModule &module,
                                      const facebook::jsi::Value *,
                                      size_t count) {
    auto &self = static_cast<Installer &>(module);
    auto &state = *self.session_;
    if (state.closed || count != 0)
      throw facebook::jsi::JSError(rt, "Invalid GPU install request");
    auto &manager = state.*self.slot_;
    if (!manager) {
      try {
        manager = self.start_(rt, self.jsInvoker_);
      } catch (const std::exception &e) {
        throw facebook::jsi::JSError(
            rt, self.name_ + " installation failed: " + e.what());
      }
    }
    return facebook::jsi::Value(static_cast<bool>(manager));
  }
  std::shared_ptr<Session> session_;
  Manager Session::*slot_;
  Start start_;
};

template <class Host> void attach(Host &host, float density) {
  auto session = std::make_shared<Session>();
  host.addTeardownHook([session] { session->close(); });
  host.registerTurboModule("WebGPUModule", [session](Invoker invoker) {
    return std::make_shared<Installer>("WebGPUModule", std::move(invoker),
                                       session, &Session::webgpu, startWebGPU);
  });
  host.registerTurboModule("RNSkiaModule", [session, density](Invoker invoker) {
    return std::make_shared<Installer>(
        "RNSkiaModule", std::move(invoker), session, &Session::skia,
        [density](auto &rt, Invoker js) {
          return startSkia(rt, std::move(js), density);
        });
  });
}
} // namespace rnqnx::gpu
