#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace portal {

// Minimal JSON value for manifests and catalogs. Supports the full JSON
// grammar (objects, arrays, strings with \uXXXX escapes, numbers, booleans,
// null); numbers are kept as double.
class JsonValue {
 public:
  enum class Type { Null, Bool, Number, String, Array, Object };

  JsonValue() = default;

  Type type() const { return type_; }
  bool is_null() const { return type_ == Type::Null; }
  bool is_bool() const { return type_ == Type::Bool; }
  bool is_number() const { return type_ == Type::Number; }
  bool is_string() const { return type_ == Type::String; }
  bool is_array() const { return type_ == Type::Array; }
  bool is_object() const { return type_ == Type::Object; }

  bool as_bool(bool fallback = false) const { return is_bool() ? bool_ : fallback; }
  double as_number(double fallback = 0.0) const { return is_number() ? number_ : fallback; }
  const std::string& as_string() const;
  std::string string_or(const std::string& fallback) const {
    return is_string() ? string_ : fallback;
  }

  const std::vector<JsonValue>& items() const;
  const std::map<std::string, JsonValue>& members() const;

  // Object member lookup; returns a shared null value when absent.
  const JsonValue& operator[](const std::string& key) const;
  bool has(const std::string& key) const;

  // Parses `text`; on failure returns false and sets `error` (with offset).
  static bool parse(const std::string& text, JsonValue& out, std::string* error = nullptr);

 private:
  friend class JsonParser;
  Type type_ = Type::Null;
  bool bool_ = false;
  double number_ = 0.0;
  std::string string_;
  std::vector<JsonValue> array_;
  std::map<std::string, JsonValue> object_;
};

}  // namespace portal
