// SPDX-License-Identifier: MIT
#pragma once

#include "HostSettings.h"

#include <QJsonObject>

#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rnqnx::embedhost {

/// Reads the members of one object of a settings snapshot. Every reader
/// throws `<code>/malformed`, naming the member, when it is missing or of
/// another type: a snapshot is passed on as the host wrote it or not at all.
class SettingsJson final {
 public:
  SettingsJson(const SettingsService& service, QJsonObject object)
      : service_(service), object_(std::move(object)) {}

  bool boolean(const char* member) const;
  double number(const char* member) const;
  std::string text(const char* member) const;
  /// Absent when the object has no such member.
  std::optional<double> optionalNumber(const char* member) const;
  std::optional<std::string> optionalText(const char* member) const;
  /// The objects of an array member, in order.
  std::vector<SettingsJson> objects(const char* member) const;

  /// The value of a string member that is one of `names`, a range of
  /// (name, value) pairs.
  template <typename Names>
  auto oneOf(const char* member, const Names& names) const {
    const std::string written = text(member);
    for (const auto& [name, value] : names) {
      if (written == name) return value;
    }
    throw malformed(member);
  }
  template <typename Value>
  Value oneOf(const char* member, std::initializer_list<std::pair<std::string_view, Value>> names) const {
    return oneOf<std::initializer_list<std::pair<std::string_view, Value>>>(member, names);
  }

 private:
  std::runtime_error malformed(const char* member) const;

  SettingsService service_;
  QJsonObject object_;
};

}  // namespace rnqnx::embedhost
