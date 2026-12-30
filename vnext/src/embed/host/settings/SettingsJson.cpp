// SPDX-License-Identifier: MIT
#include "SettingsJson.h"

#include "HostError.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QLatin1StringView>

namespace rnqnx::embedhost {

std::runtime_error SettingsJson::malformed(const char* member) const {
  std::string code(service_.code);
  code.append("/malformed");
  std::string detail("the host's answer has no usable \"");
  detail.append(member).append("\"");
  return codedError(code, detail);
}

bool SettingsJson::boolean(const char* member) const {
  const QJsonValue value = object_.value(QLatin1StringView(member));
  if (!value.isBool()) throw malformed(member);
  return value.toBool();
}

double SettingsJson::number(const char* member) const {
  const QJsonValue value = object_.value(QLatin1StringView(member));
  if (!value.isDouble()) throw malformed(member);
  return value.toDouble();
}

std::string SettingsJson::text(const char* member) const {
  const QJsonValue value = object_.value(QLatin1StringView(member));
  if (!value.isString()) throw malformed(member);
  return value.toString().toStdString();
}

std::optional<double> SettingsJson::optionalNumber(const char* member) const {
  if (!object_.contains(QLatin1StringView(member))) return std::nullopt;
  return number(member);
}

std::optional<std::string> SettingsJson::optionalText(const char* member) const {
  if (!object_.contains(QLatin1StringView(member))) return std::nullopt;
  return text(member);
}

std::vector<SettingsJson> SettingsJson::objects(const char* member) const {
  const QJsonValue value = object_.value(QLatin1StringView(member));
  if (!value.isArray()) throw malformed(member);
  std::vector<SettingsJson> objects;
  for (const QJsonValue element : value.toArray()) {
    if (!element.isObject()) throw malformed(member);
    objects.emplace_back(service_, element.toObject());
  }
  return objects;
}

}  // namespace rnqnx::embedhost
