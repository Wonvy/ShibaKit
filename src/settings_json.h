#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace settings_web::json {

struct Value;
using Array = std::vector<Value>;
using Object = std::map<std::wstring, Value, std::less<>>;

struct Value {
  using Variant = std::variant<std::nullptr_t, bool, std::int64_t, double, std::wstring, Array, Object>;
  Variant data;

  Value() : data(nullptr) {}
  Value(std::nullptr_t) : data(nullptr) {}
  Value(bool v) : data(v) {}
  Value(int v) : data(static_cast<std::int64_t>(v)) {}
  Value(unsigned v) : data(static_cast<std::int64_t>(v)) {}
  Value(long v) : data(static_cast<std::int64_t>(v)) {}
  Value(unsigned long v) : data(static_cast<std::int64_t>(v)) {}
  Value(std::int64_t v) : data(v) {}
  Value(double v) : data(v) {}
  Value(const wchar_t *v) : data(v ? std::wstring(v) : std::wstring()) {}
  Value(std::wstring_view v) : data(std::wstring(v)) {}
  Value(std::wstring v) : data(std::move(v)) {}
  Value(Array v) : data(std::move(v)) {}
  Value(Object v) : data(std::move(v)) {}

  bool isNull() const { return std::holds_alternative<std::nullptr_t>(data); }
  bool isBool() const { return std::holds_alternative<bool>(data); }
  bool isInt() const { return std::holds_alternative<std::int64_t>(data); }
  bool isDouble() const { return std::holds_alternative<double>(data); }
  bool isNumber() const { return isInt() || isDouble(); }
  bool isString() const { return std::holds_alternative<std::wstring>(data); }
  bool isArray() const { return std::holds_alternative<Array>(data); }
  bool isObject() const { return std::holds_alternative<Object>(data); }

  bool asBool(bool fallback = false) const {
    if (auto *p = std::get_if<bool>(&data)) return *p;
    return fallback;
  }
  std::int64_t asInt(std::int64_t fallback = 0) const {
    if (auto *p = std::get_if<std::int64_t>(&data)) return *p;
    if (auto *d = std::get_if<double>(&data)) return static_cast<std::int64_t>(*d);
    return fallback;
  }
  double asDouble(double fallback = 0.0) const {
    if (auto *d = std::get_if<double>(&data)) return *d;
    if (auto *p = std::get_if<std::int64_t>(&data)) return static_cast<double>(*p);
    return fallback;
  }
  std::wstring asString(std::wstring_view fallback = {}) const {
    if (auto *p = std::get_if<std::wstring>(&data)) return *p;
    return std::wstring(fallback);
  }
  const Array &asArray() const {
    static const Array empty;
    if (auto *p = std::get_if<Array>(&data)) return *p;
    return empty;
  }
  const Object &asObject() const {
    static const Object empty;
    if (auto *p = std::get_if<Object>(&data)) return *p;
    return empty;
  }

  const Value *find(std::wstring_view key) const {
    if (auto *obj = std::get_if<Object>(&data)) {
      if (auto it = obj->find(key); it != obj->end()) return &it->second;
    }
    return nullptr;
  }
  bool has(std::wstring_view key) const { return find(key) != nullptr; }
  std::wstring str(std::wstring_view key, std::wstring_view fallback = {}) const {
    auto *v = find(key);
    return v ? v->asString(fallback) : std::wstring(fallback);
  }
  std::int64_t num(std::wstring_view key, std::int64_t fallback = 0) const {
    auto *v = find(key);
    return v ? v->asInt(fallback) : fallback;
  }
  bool flag(std::wstring_view key, bool fallback = false) const {
    auto *v = find(key);
    return v ? v->asBool(fallback) : fallback;
  }

  bool operator==(const Value &) const = default;
};

Value parse(std::wstring_view input);
std::wstring stringify(const Value &value);

} // namespace settings_web::json
