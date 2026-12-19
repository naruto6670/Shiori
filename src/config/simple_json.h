#pragma once

#include <map>
#include <string>
#include <vector>

namespace galpad {

class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    JsonValue() = default;
    static JsonValue MakeNull() { return JsonValue{}; }
    static JsonValue MakeBool(bool v) {
        JsonValue j; j.type_ = Type::Bool; j.bool_ = v; return j;
    }
    static JsonValue MakeNumber(double v) {
        JsonValue j; j.type_ = Type::Number; j.num_ = v; return j;
    }
    static JsonValue MakeString(std::string v) {
        JsonValue j; j.type_ = Type::String; j.str_ = std::move(v); return j;
    }
    static JsonValue MakeArray() {
        JsonValue j; j.type_ = Type::Array; return j;
    }
    static JsonValue MakeObject() {
        JsonValue j; j.type_ = Type::Object; return j;
    }

    Type GetType() const { return type_; }
    bool IsNull() const { return type_ == Type::Null; }
    bool IsBool() const { return type_ == Type::Bool; }
    bool IsNumber() const { return type_ == Type::Number; }
    bool IsString() const { return type_ == Type::String; }
    bool IsArray() const { return type_ == Type::Array; }
    bool IsObject() const { return type_ == Type::Object; }

    bool AsBool(bool def = false) const { return IsBool() ? bool_ : def; }
    double AsNumber(double def = 0.0) const { return IsNumber() ? num_ : def; }
    int AsInt(int def = 0) const { return IsNumber() ? static_cast<int>(num_) : def; }
    const std::string& AsString() const { return str_; }
    const std::vector<JsonValue>& AsArray() const { return arr_; }
    std::vector<JsonValue>& MutableArray() { type_ = Type::Array; return arr_; }
    const std::map<std::string, JsonValue>& AsObject() const { return obj_; }
    std::map<std::string, JsonValue>& MutableObject() { type_ = Type::Object; return obj_; }

    const JsonValue* Find(const std::string& key) const {
        if (!IsObject()) return nullptr;
        auto it = obj_.find(key);
        return it == obj_.end() ? nullptr : &it->second;
    }
    void Set(const std::string& key, JsonValue val) {
        type_ = Type::Object;
        obj_[key] = std::move(val);
    }
    void Push(JsonValue val) {
        type_ = Type::Array;
        arr_.push_back(std::move(val));
    }

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    double num_ = 0.0;
    std::string str_;
    std::vector<JsonValue> arr_;
    std::map<std::string, JsonValue> obj_;
};

bool ParseJson(const std::string& text, JsonValue& out, std::string& error);
std::string DumpJson(const JsonValue& value, int indent = 2);

} // namespace galpad
