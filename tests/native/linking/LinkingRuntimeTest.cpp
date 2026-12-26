// SPDX-License-Identifier: MIT
// Deep-link input through React Native's public Linking API on the Qt/Hermes
// host: the launch URL, URLs delivered while running (from another thread, and
// before JavaScript listens), the URL check and the honest openURL rejection.
// Host evidence only; no launcher, shell or device is involved.
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QFile>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
using rnqnx::runtime::QtReactHost;

void require(bool success, const std::string& message) {
  if (!success) throw std::runtime_error(message);
}

struct Fixture {
  QQmlEngine engine;
  rnqnx::views::QtQuickItemFactory factory{engine};
  QQuickItem root;
  rnqnx::fabric::QtQuickMountingLayer layer{factory, root, 1};
  rnqnx::fabric::ShadowViewMutationAdapter adapter{layer};
  std::unique_ptr<QtReactHost> host{std::make_unique<QtReactHost>(adapter)};

  void install() {
    host->installTurboModuleBinding();
    host->installComponentProvider();
    host->installPlatformConstants();
    host->installTimers();
  }
  void evaluate(const std::string& source, const char* name = "linking-assert.js") {
    require(host->evaluate(source, name), host->lastError().toStdString());
  }
  void pump() {
    for (int i = 0; i < 5; ++i) host->pumpEvents();
  }
  void assertJS(const std::string& expression) {
    evaluate("if (!(" + expression + ")) throw new Error('Linking assertion failed: ' + " +
             "JSON.stringify({initial: p.initial, events: p.events, rejection: p.rejection}));");
  }
};

void launchAndRuntimeURLs(const std::string& bundle) {
  Fixture fixture;
  fixture.host->setInitialURL(std::string("photos://asset/1?from=camera"));
  // Arrives before JavaScript listens: kept, then delivered once it does.
  require(fixture.host->deliverURL("photos://early"), "Early URL refused");
  fixture.install();
  fixture.evaluate(bundle, "linking.bundle.js");
  fixture.pump();
  fixture.evaluate("globalThis.p = globalThis.__rnqnxLinkingProbe;");
  fixture.assertJS("p.initial === 'photos://asset/1?from=camera'");
  fixture.assertJS("p.rejection === 'E_LINKING_UNSUPPORTED'");
  fixture.assertJS("JSON.stringify(p.events) === '[\"photos://early\"]'");

  // A URL handed over by another thread (the one-instance socket runs on the
  // GUI thread; any producer thread must work).
  std::thread producer([&] { require(fixture.host->deliverURL("photos://asset/2"), "URL refused"); });
  producer.join();
  fixture.pump();
  fixture.assertJS("JSON.stringify(p.events) === '[\"photos://early\",\"photos://asset/2\"]'");

  // Not a URL, a control character, no scheme: refused and never reach JS.
  require(!fixture.host->deliverURL("not a url"), "Spaced text accepted");
  require(!fixture.host->deliverURL("photos://a\nquit"), "Line break accepted");
  require(!fixture.host->deliverURL("://nothing"), "Empty scheme accepted");
  require(!fixture.host->deliverURL(std::string(5000, 'a').insert(0, "x:")), "Oversized URL accepted");

  // With no listener, the module keeps URLs for the next one.
  fixture.evaluate("p.unsubscribe(); p.events.length = 0;");
  require(fixture.host->deliverURL("photos://asset/3"), "URL refused");
  fixture.pump();
  fixture.assertJS("p.events.length === 0");
  fixture.evaluate("p.subscribe();");
  fixture.pump();
  fixture.assertJS("JSON.stringify(p.events) === '[\"photos://asset/3\"]'");
  fixture.host.reset();
}

void noLaunchURL(const std::string& bundle) {
  Fixture fixture;
  fixture.install();
  fixture.evaluate(bundle, "linking.bundle.js");
  fixture.pump();
  fixture.evaluate("globalThis.p = globalThis.__rnqnxLinkingProbe;");
  fixture.assertJS("p.initial === null && p.events.length === 0");
  // An unacceptable launch URL is ignored, not passed through.
  Fixture invalid;
  invalid.host->setInitialURL(std::string("no scheme here"));
  invalid.install();
  invalid.evaluate(bundle, "linking.bundle.js");
  invalid.pump();
  invalid.evaluate("globalThis.p = globalThis.__rnqnxLinkingProbe;");
  invalid.assertJS("p.initial === null");
}
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication application(argc, argv);
  try {
    require(argc >= 2, "Usage: linking-runtime <production-bundle>");
    QFile input(QString::fromLocal8Bit(argv[1]));
    require(input.open(QIODevice::ReadOnly), "Cannot open the Linking Metro fixture");
    const auto bundle = input.readAll().toStdString();
    require(!bundle.empty(), "Empty Linking Metro fixture");
    launchAndRuntimeURLs(bundle);
    noLaunchURL(bundle);
    std::printf("RNQNX_LINKING_RUNTIME_OK launch, runtime, early and refused URLs; Qt/Hermes host only\n");
    return 0;
  } catch (const std::exception& error) {
    std::fprintf(stderr, "RNQNX_LINKING_TEST_ERROR %s\n", error.what());
    return 1;
  }
}
