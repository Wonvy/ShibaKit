#include "settings_json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <stdexcept>

namespace settings_web::json {
namespace {

struct Parser {
  std::wstring_view input;
  size_t pos = 0;

  void skipSpace() {
    while (pos < input.size()) {
      const wchar_t ch = input[pos];
      if (ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n') ++pos;
      else break;
    }
  }

  wchar_t peek() {
    skipSpace();
    if (pos >= input.size()) throw std::runtime_error("Unexpected end of JSON");
    return input[pos];
  }

  void expect(wchar_t ch) {
    skipSpace();
    if (pos >= input.size() || input[pos] != ch) throw std::runtime_error("Unexpected JSON token");
    ++pos;
  }

  unsigned hex4() {
    if (pos + 4 > input.size()) throw std::runtime_error("Truncated unicode escape");
    unsigned value = 0;
    for (int i = 0; i < 4; ++i) {
      const wchar_t ch = input[pos++];
      value <<= 4;
      if (ch >= L'0' && ch <= L'9') value |= static_cast<unsigned>(ch - L'0');
      else if (ch >= L'a' && ch <= L'f') value |= static_cast<unsigned>(ch - L'a' + 10);
      else if (ch >= L'A' && ch <= L'F') value |= static_cast<unsigned>(ch - L'A' + 10);
      else throw std::runtime_error("Invalid hex digit in unicode escape");
    }
    return value;
  }

  std::wstring parseString() {
    expect(L'"');
    std::wstring out;
    while (pos < input.size()) {
      const wchar_t ch = input[pos++];
      if (ch == L'"') return out;
      if (ch < 0x20) throw std::runtime_error("Unescaped control character in JSON string");
      if (ch != L'\\') {
        out.push_back(ch);
        continue;
      }
      if (pos >= input.size()) throw std::runtime_error("Incomplete escape in JSON string");
      const wchar_t esc = input[pos++];
      switch (esc) {
      case L'"': out.push_back(L'"'); break;
      case L'\\': out.push_back(L'\\'); break;
      case L'/': out.push_back(L'/'); break;
      case L'b': out.push_back(L'\b'); break;
      case L'f': out.push_back(L'\f'); break;
      case L'n': out.push_back(L'\n'); break;
      case L'r': out.push_back(L'\r'); break;
      case L't': out.push_back(L'\t'); break;
      case L'u': {
        const unsigned unit = hex4();
        out.push_back(static_cast<wchar_t>(unit));
        break;
      }
      default:
        throw std::runtime_error("Invalid JSON escape sequence");
      }
    }
    throw std::runtime_error("Unterminated JSON string");
  }

  Value parseNumber() {
    const size_t start = pos;
    if (input[pos] == L'-') ++pos;
    if (pos >= input.size()) throw std::runtime_error("Invalid JSON number");
    if (input[pos] == L'0') {
      ++pos;
    } else if (input[pos] >= L'1' && input[pos] <= L'9') {
      while (pos < input.size() && input[pos] >= L'0' && input[pos] <= L'9') ++pos;
    } else {
      throw std::runtime_error("Invalid JSON number");
    }
    bool isFloat = false;
    if (pos < input.size() && input[pos] == L'.') {
      isFloat = true;
      ++pos;
      if (pos >= input.size() || input[pos] < L'0' || input[pos] > L'9')
        throw std::runtime_error("Invalid JSON fraction");
      while (pos < input.size() && input[pos] >= L'0' && input[pos] <= L'9') ++pos;
    }
    if (pos < input.size() && (input[pos] == L'e' || input[pos] == L'E')) {
      isFloat = true;
      ++pos;
      if (pos < input.size() && (input[pos] == L'+' || input[pos] == L'-')) ++pos;
      if (pos >= input.size() || input[pos] < L'0' || input[pos] > L'9')
        throw std::runtime_error("Invalid JSON exponent");
      while (pos < input.size() && input[pos] >= L'0' && input[pos] <= L'9') ++pos;
    }
    std::wstring token(input.substr(start, pos - start));
    wchar_t *end = nullptr;
    if (!isFloat) {
      errno = 0;
      const long long integer = std::wcstoll(token.c_str(), &end, 10);
      if (errno == 0 && end == token.c_str() + token.size())
        return Value(static_cast<std::int64_t>(integer));
    }
    errno = 0;
    const double number = std::wcstod(token.c_str(), &end);
    if (errno != 0 || end != token.c_str() + token.size() || !std::isfinite(number))
      throw std::runtime_error("JSON number out of range");
    return Value(number);
  }

  Value parseValue() {
    const wchar_t ch = peek();
    if (ch == L'"') return Value(parseString());
    if (ch == L'{') {
      expect(L'{');
      Object obj;
      if (peek() == L'}') {
        ++pos;
        return Value(std::move(obj));
      }
      for (;;) {
        auto key = parseString();
        expect(L':');
        obj.insert_or_assign(std::move(key), parseValue());
        const wchar_t next = peek();
        if (next == L',') {
          ++pos;
          continue;
        }
        if (next == L'}') {
          ++pos;
          return Value(std::move(obj));
        }
        throw std::runtime_error("Expected ',' or '}' in JSON object");
      }
    }
    if (ch == L'[') {
      expect(L'[');
      Array arr;
      if (peek() == L']') {
        ++pos;
        return Value(std::move(arr));
      }
      for (;;) {
        arr.push_back(parseValue());
        const wchar_t next = peek();
        if (next == L',') {
          ++pos;
          continue;
        }
        if (next == L']') {
          ++pos;
          return Value(std::move(arr));
        }
        throw std::runtime_error("Expected ',' or ']' in JSON array");
      }
    }
    if (ch == L't' && input.substr(pos, 4) == L"true") {
      pos += 4;
      return Value(true);
    }
    if (ch == L'f' && input.substr(pos, 5) == L"false") {
      pos += 5;
      return Value(false);
    }
    if (ch == L'n' && input.substr(pos, 4) == L"null") {
      pos += 4;
      return Value(nullptr);
    }
    if (ch == L'-' || (ch >= L'0' && ch <= L'9')) return parseNumber();
    throw std::runtime_error("Unexpected character in JSON");
  }
};

void appendString(std::wstring &out, std::wstring_view text) {
  out.push_back(L'"');
  for (const wchar_t ch : text) {
    switch (ch) {
    case L'"': out += L"\\\""; break;
    case L'\\': out += L"\\\\"; break;
    case L'\b': out += L"\\b"; break;
    case L'\f': out += L"\\f"; break;
    case L'\n': out += L"\\n"; break;
    case L'\r': out += L"\\r"; break;
    case L'\t': out += L"\\t"; break;
    default:
      if (ch < 0x20 || ch == 0x2028 || ch == 0x2029) {
        wchar_t buf[8]{};
        swprintf_s(buf, L"\\u%04X", static_cast<unsigned>(ch));
        out += buf;
      } else {
        out.push_back(ch);
      }
      break;
    }
  }
  out.push_back(L'"');
}

void writeValue(std::wstring &out, const Value &value) {
  if (value.isNull()) {
    out += L"null";
  } else if (value.isBool()) {
    out += value.asBool() ? L"true" : L"false";
  } else if (value.isInt()) {
    out += std::to_wstring(value.asInt());
  } else if (value.isDouble()) {
    const double number = value.asDouble();
    if (!std::isfinite(number)) {
      out += L"null";
    } else {
      wchar_t buf[64]{};
      swprintf_s(buf, L"%.15g", number);
      out += buf;
    }
  } else if (value.isString()) {
    appendString(out, value.asString());
  } else if (value.isArray()) {
    out.push_back(L'[');
    const auto &arr = value.asArray();
    for (size_t i = 0; i < arr.size(); ++i) {
      if (i > 0) out.push_back(L',');
      writeValue(out, arr[i]);
    }
    out.push_back(L']');
  } else if (value.isObject()) {
    out.push_back(L'{');
    const auto &obj = value.asObject();
    bool first = true;
    for (const auto &[key, val] : obj) {
      if (!first) out.push_back(L',');
      first = false;
      appendString(out, key);
      out.push_back(L':');
      writeValue(out, val);
    }
    out.push_back(L'}');
  }
}

} // namespace

Value parse(std::wstring_view input) {
  Parser parser{input, 0};
  Value root = parser.parseValue();
  parser.skipSpace();
  if (parser.pos != parser.input.size()) throw std::runtime_error("Trailing data after JSON");
  return root;
}

std::wstring stringify(const Value &value) {
  std::wstring out;
  out.reserve(128);
  writeValue(out, value);
  return out;
}

} // namespace settings_web::json
