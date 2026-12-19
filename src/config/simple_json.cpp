#include "config/simple_json.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace galpad {
namespace {

class Parser {
public:
    explicit Parser(const std::string& src) : s_(src) {}

    bool Parse(JsonValue& out, std::string& err) {
        // Skip optional UTF-8 BOM
        if (s_.size() >= 3 &&
            static_cast<unsigned char>(s_[0]) == 0xEF &&
            static_cast<unsigned char>(s_[1]) == 0xBB &&
            static_cast<unsigned char>(s_[2]) == 0xBF) {
            pos_ = 3;
        }
        SkipWs();
        if (!ParseValue(out, err)) return false;
        SkipWs();
        if (pos_ != s_.size()) {
            err = "Unexpected trailing characters at position " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    void SkipWs() {
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool ParseValue(JsonValue& out, std::string& err) {
        if (pos_ >= s_.size()) {
            err = "Unexpected end of JSON input";
            return false;
        }
        char c = s_[pos_];
        if (c == '{') return ParseObject(out, err);
        if (c == '[') return ParseArray(out, err);
        if (c == '"') {
            std::string str;
            if (!ParseString(str, err)) return false;
            out = JsonValue::MakeString(std::move(str));
            return true;
        }
        if (c == 't') return ParseLiteral("true", JsonValue::MakeBool(true), out, err);
        if (c == 'f') return ParseLiteral("false", JsonValue::MakeBool(false), out, err);
        if (c == 'n') return ParseLiteral("null", JsonValue::MakeNull(), out, err);
        if (c == '-' || (c >= '0' && c <= '9')) return ParseNumber(out, err);
        err = "Unexpected character at position " + std::to_string(pos_);
        return false;
    }

    bool ParseLiteral(const char* lit, JsonValue val, JsonValue& out, std::string& err) {
        size_t len = std::char_traits<char>::length(lit);
        if (s_.compare(pos_, len, lit) == 0) {
            pos_ += len;
            out = std::move(val);
            return true;
        }
        err = "Invalid literal at position " + std::to_string(pos_);
        return false;
    }

    static void AppendUtf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool ParseHex4(uint32_t& code) {
        if (pos_ + 4 > s_.size()) return false;
        code = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            code <<= 4;
            if (c >= '0' && c <= '9') code |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') code |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') code |= static_cast<uint32_t>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool ParseString(std::string& out, std::string& err) {
        ++pos_; // skip opening '"'
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    err = "Unterminated escape sequence";
                    return false;
                }
                char esc = s_[pos_++];
                switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0;
                    if (!ParseHex4(cp)) {
                        err = "Invalid unicode escape";
                        return false;
                    }
                    if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 2 <= s_.size() &&
                        s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        uint32_t low = 0;
                        if (!ParseHex4(low) || low < 0xDC00 || low > 0xDFFF) {
                            err = "Invalid unicode surrogate pair";
                            return false;
                        }
                        cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    }
                    AppendUtf8(out, cp);
                    break;
                }
                default:
                    err = "Invalid escape character";
                    return false;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated string";
        return false;
    }

    bool ParseNumber(JsonValue& out, std::string& err) {
        size_t start = pos_;
        if (s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            err = "Invalid number at position " + std::to_string(start);
            return false;
        }
        if (s_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                err = "Invalid fractional number";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                err = "Invalid exponent";
                return false;
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        std::string token = s_.substr(start, pos_ - start);
        char* end = nullptr;
        double val = std::strtod(token.c_str(), &end);
        out = JsonValue::MakeNumber(val);
        return true;
    }

    bool ParseArray(JsonValue& out, std::string& err) {
        ++pos_; // skip '['
        out = JsonValue::MakeArray();
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            SkipWs();
            JsonValue elem;
            if (!ParseValue(elem, err)) return false;
            out.Push(std::move(elem));
            SkipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            err = "Expected ',' or ']' in array at position " + std::to_string(pos_);
            return false;
        }
        err = "Unterminated array";
        return false;
    }

    bool ParseObject(JsonValue& out, std::string& err) {
        ++pos_; // skip '{'
        out = JsonValue::MakeObject();
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != '"') {
                err = "Expected string key in object at position " + std::to_string(pos_);
                return false;
            }
            std::string key;
            if (!ParseString(key, err)) return false;
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "Expected ':' after object key at position " + std::to_string(pos_);
                return false;
            }
            ++pos_;
            SkipWs();
            JsonValue val;
            if (!ParseValue(val, err)) return false;
            out.Set(key, std::move(val));
            SkipWs();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            err = "Expected ',' or '}' in object at position " + std::to_string(pos_);
            return false;
        }
        err = "Unterminated object";
        return false;
    }

    const std::string& s_;
    size_t pos_ = 0;
};

void WriteEscapedString(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    out.push_back('"');
}

void WriteIndent(std::string& out, int depth, int indent) {
    if (indent <= 0) return;
    out.append(static_cast<size_t>(depth * indent), ' ');
}

void WriteJson(std::string& out, const JsonValue& v, int depth, int indent) {
    switch (v.GetType()) {
    case JsonValue::Type::Null:
        out += "null";
        break;
    case JsonValue::Type::Bool:
        out += v.AsBool() ? "true" : "false";
        break;
    case JsonValue::Type::Number: {
        double d = v.AsNumber();
        if (std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 1e15) {
            out += std::to_string(static_cast<long long>(d));
        } else {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.6g", d);
            out += buf;
        }
        break;
    }
    case JsonValue::Type::String:
        WriteEscapedString(out, v.AsString());
        break;
    case JsonValue::Type::Array: {
        const auto& arr = v.AsArray();
        if (arr.empty()) {
            out += "[]";
            break;
        }
        out.push_back('[');
        if (indent > 0) out.push_back('\n');
        for (size_t i = 0; i < arr.size(); ++i) {
            WriteIndent(out, depth + 1, indent);
            WriteJson(out, arr[i], depth + 1, indent);
            if (i + 1 < arr.size()) out.push_back(',');
            if (indent > 0) out.push_back('\n');
        }
        WriteIndent(out, depth, indent);
        out.push_back(']');
        break;
    }
    case JsonValue::Type::Object: {
        const auto& obj = v.AsObject();
        if (obj.empty()) {
            out += "{}";
            break;
        }
        out.push_back('{');
        if (indent > 0) out.push_back('\n');
        size_t i = 0;
        for (const auto& [k, val] : obj) {
            WriteIndent(out, depth + 1, indent);
            WriteEscapedString(out, k);
            out += (indent > 0) ? ": " : ":";
            WriteJson(out, val, depth + 1, indent);
            if (++i < obj.size()) out.push_back(',');
            if (indent > 0) out.push_back('\n');
        }
        WriteIndent(out, depth, indent);
        out.push_back('}');
        break;
    }
    }
}

} // namespace

bool ParseJson(const std::string& text, JsonValue& out, std::string& error) {
    Parser p(text);
    return p.Parse(out, error);
}

std::string DumpJson(const JsonValue& value, int indent) {
    std::string out;
    WriteJson(out, value, 0, indent);
    if (indent > 0) out.push_back('\n');
    return out;
}

} // namespace galpad
