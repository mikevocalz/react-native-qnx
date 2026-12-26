#include "JsonToDynamic.h"

#include <QJsonArray>
#include <QJsonValue>

#include <cmath>

namespace rnqnx::embed {
namespace {

folly::dynamic toDynamic(const QJsonValue& value) {
  switch (value.type()) {
    case QJsonValue::Null:
    case QJsonValue::Undefined:
      return nullptr;
    case QJsonValue::Bool:
      return value.toBool();
    case QJsonValue::Double: {
      const double number = value.toDouble();
      double whole = 0;
      if (std::modf(number, &whole) == 0.0 && std::abs(number) <= 9007199254740992.0) {
        return static_cast<int64_t>(number);
      }
      return number;
    }
    case QJsonValue::String:
      return value.toString().toStdString();
    case QJsonValue::Array: {
      folly::dynamic array = folly::dynamic::array();
      for (const QJsonValue& element : value.toArray()) array.push_back(toDynamic(element));
      return array;
    }
    case QJsonValue::Object:
      return jsonObjectToDynamic(value.toObject());
  }
  return nullptr;
}

}  // namespace

folly::dynamic jsonObjectToDynamic(const QJsonObject& object) {
  folly::dynamic result = folly::dynamic::object();
  for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
    result[it.key().toStdString()] = toDynamic(it.value());
  }
  return result;
}

}  // namespace rnqnx::embed
