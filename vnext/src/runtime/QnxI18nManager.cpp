// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/QnxI18nManager.h"

#include <QGuiApplication>
#include <QLocale>
#include <QCoreApplication>
#include <QSettings>

#include <string>
#include <utility>

namespace rnqnx::runtime {
namespace jsi = facebook::jsi;

namespace {

constexpr const char* kGroup = "ReactNative/I18nManager";
constexpr const char* kAllowRTL = "allowRTL";
constexpr const char* kForceRTL = "forceRTL";
constexpr const char* kSwapLeftAndRight = "swapLeftAndRightInRTL";

bool boolArgument(jsi::Runtime& runtime, const jsi::Value* args, size_t count, const char* method) {
  if (count != 1 || !args[0].isBool()) {
    throw jsi::JSError(runtime, std::string("I18nManager.") + method + ": expected one boolean");
  }
  return args[0].getBool();
}

// QSettings is reentrant: each call uses its own instance, so this is safe on
// the JavaScript thread. Saved for the next start, as React Native documents.
// QSettings() refuses to read or write (AccessError) when the application has
// no organization name, and a host is not required to set one.
QString settingsOrganization() {
  const QString organization = QCoreApplication::organizationName();
  return organization.isEmpty() ? QStringLiteral("react-native-qnx") : organization;
}

QString settingsApplication() {
  const QString application = QCoreApplication::applicationName();
  return application.isEmpty() ? QStringLiteral("app") : application;
}

void save(jsi::Runtime& runtime, const char* key, bool value) {
  QSettings settings(settingsOrganization(), settingsApplication());
  settings.beginGroup(QLatin1StringView(kGroup));
  settings.setValue(QLatin1StringView(key), value);
  settings.endGroup();
  settings.sync();
  if (settings.status() != QSettings::NoError) {
    throw jsi::JSError(runtime, std::string("E_I18N_NOT_SAVED: I18nManager could not save ") + key + " to " +
                                    settings.fileName().toStdString());
  }
}

}  // namespace

I18nState I18nState::read() {
  I18nState state;
  QSettings settings(settingsOrganization(), settingsApplication());
  settings.beginGroup(QLatin1StringView(kGroup));
  state.allowRTL = settings.value(QLatin1StringView(kAllowRTL), true).toBool();
  state.forceRTL = settings.value(QLatin1StringView(kForceRTL), false).toBool();
  state.swapLeftAndRightInRTL = settings.value(QLatin1StringView(kSwapLeftAndRight), true).toBool();
  settings.endGroup();
  const QLocale locale;
  state.localeIsRTL = locale.textDirection() == Qt::RightToLeft ||
                      (qGuiApp != nullptr && QGuiApplication::layoutDirection() == Qt::RightToLeft);
  state.localeIdentifier = locale.name().toStdString();
  return state;
}

QnxI18nManager::QnxI18nManager(std::shared_ptr<facebook::react::CallInvoker> jsInvoker, I18nState state)
    : facebook::react::TurboModule(kModuleName, std::move(jsInvoker)), state_(std::move(state)) {
  methodMap_["getConstants"] = MethodMetadata{0, getConstants};
  methodMap_["allowRTL"] = MethodMetadata{1, allowRTL};
  methodMap_["forceRTL"] = MethodMetadata{1, forceRTL};
  methodMap_["swapLeftAndRightInRTL"] = MethodMetadata{1, swapLeftAndRightInRTL};
}

jsi::Value QnxI18nManager::getConstants(jsi::Runtime& runtime, facebook::react::TurboModule& module,
                                        const jsi::Value*, size_t) {
  const auto& state = static_cast<QnxI18nManager&>(module).state_;
  jsi::Object constants(runtime);
  constants.setProperty(runtime, "isRTL", state.isRTL());
  constants.setProperty(runtime, "doLeftAndRightSwapInRTL", state.swapLeftAndRightInRTL);
  constants.setProperty(runtime, "localeIdentifier", jsi::String::createFromUtf8(runtime, state.localeIdentifier));
  return constants;
}

jsi::Value QnxI18nManager::allowRTL(jsi::Runtime& runtime, facebook::react::TurboModule&, const jsi::Value* args,
                                    size_t count) {
  save(runtime, kAllowRTL, boolArgument(runtime, args, count, kAllowRTL));
  return jsi::Value::undefined();
}

jsi::Value QnxI18nManager::forceRTL(jsi::Runtime& runtime, facebook::react::TurboModule&, const jsi::Value* args,
                                    size_t count) {
  save(runtime, kForceRTL, boolArgument(runtime, args, count, kForceRTL));
  return jsi::Value::undefined();
}

jsi::Value QnxI18nManager::swapLeftAndRightInRTL(jsi::Runtime& runtime, facebook::react::TurboModule&,
                                                 const jsi::Value* args, size_t count) {
  save(runtime, kSwapLeftAndRight, boolArgument(runtime, args, count, kSwapLeftAndRight));
  return jsi::Value::undefined();
}

}  // namespace rnqnx::runtime
