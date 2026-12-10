#pragma once

#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <functional>
#include <type_traits>
#include "utf8.h"

struct JsonValue;

struct JsonArray : public std::vector<JsonValue> {
    using std::vector<JsonValue>::vector;
    void append(const JsonValue& v);
    bool isEmpty() const { return empty(); }
    int count() const { return (int)size(); }
};

struct JsonObject : public std::map<std::string, JsonValue> {
    using std::map<std::string, JsonValue>::map;
    bool contains(const std::string& key) const;
    JsonValue value(const std::string& key, const JsonValue& def) const;
    JsonValue value(const std::string& key) const;
    bool isEmpty() const { return empty(); }
    std::vector<std::string> keys() const;
};

struct JsonString : public std::string {
    using std::string::string;
    JsonString(const std::string& s = "") : std::string(s) {}
    std::wstring toStdWString() const { return utf8_decode(*this); }
    std::string toStdString() const { return *this; }
};

struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool b_val = false;
    double num_val = 0.0;
    std::string str_val;
    JsonArray arr_val;
    JsonObject obj_val;

    JsonValue() : type(Null) {}
    JsonValue(bool b) : type(Bool), b_val(b) {}
    JsonValue(int n) : type(Number), num_val(n) {}
    JsonValue(unsigned int n) : type(Number), num_val(n) {}
    JsonValue(int64_t n) : type(Number), num_val((double)n) {}
    JsonValue(uint64_t n) : type(Number), num_val((double)n) {}
    JsonValue(float n) : type(Number), num_val(n) {}
    JsonValue(double n) : type(Number), num_val(n) {}
    JsonValue(char c) : type(String), str_val(1, c) {}
    JsonValue(const char* s) : type(String), str_val(s ? s : "") {}
    JsonValue(const std::string& s) : type(String), str_val(s) {}
    JsonValue(const JsonArray& a) : type(Array), arr_val(a) {}
    JsonValue(const JsonObject& o) : type(Object), obj_val(o) {}

    template<typename T, typename = std::void_t<decltype(std::declval<T>().toStdString())>,
             typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, JsonValue>>>
    JsonValue(const T& val) : type(String), str_val(val.toStdString()) {}

    JsonValue& operator=(const std::string& s) {
        type = String;
        str_val = s;
        return *this;
    }

    JsonValue& operator=(const char* s) {
        type = String;
        str_val = s ? s : "";
        return *this;
    }

    template<typename T, typename = std::void_t<decltype(std::declval<T>().toStdString())>,
             typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, JsonValue>>>
    JsonValue& operator=(const T& val) {
        type = String;
        str_val = val.toStdString();
        return *this;
    }

    double toDouble(double def = 0.0) const { return (type == Number) ? num_val : def; }
    int toInt(int def = 0) const { return (type == Number) ? (int)num_val : def; }
    int64_t toInt64(int64_t def = 0) const { return (type == Number) ? (int64_t)num_val : def; }
    bool toBool(bool def = false) const { return (type == Bool) ? b_val : def; }
    JsonString toString(const std::string& def = "") const { return (type == String) ? JsonString(str_val) : JsonString(def); }
    const JsonArray& toArray() const { return arr_val; }
    JsonArray& toArray() { return arr_val; }
    const JsonObject& toObject() const { return obj_val; }
    JsonObject& toObject() { return obj_val; }

    bool isNull() const { return type == Null; }
    bool isBool() const { return type == Bool; }
    bool isNumber() const { return type == Number; }
    bool isString() const { return type == String; }
    bool isArray() const { return type == Array; }
    bool isObject() const { return type == Object; }

    bool contains(const std::string& key) const {
        return (type == Object) && (obj_val.find(key) != obj_val.end());
    }

    JsonValue value(const std::string& key, const JsonValue& def = JsonValue()) const {
        if (type != Object) return def;
        auto it = obj_val.find(key);
        return (it != obj_val.end()) ? it->second : def;
    }

    JsonValue& operator[](const std::string& key) {
        if (type != Object) { type = Object; obj_val.clear(); }
        return obj_val[key];
    }

    const JsonValue& operator[](const std::string& key) const {
        static const JsonValue null_val;
        if (type != Object) return null_val;
        auto it = obj_val.find(key);
        return (it != obj_val.end()) ? it->second : null_val;
    }

    void append(const JsonValue& v) {
        if (type != Array) { type = Array; arr_val.clear(); }
        arr_val.push_back(v);
    }

    size_t size() const {
        if (type == Array) return arr_val.size();
        if (type == Object) return obj_val.size();
        return 0;
    }

    const JsonValue& at(size_t index) const {
        static const JsonValue null_val;
        if (type == Array && index < arr_val.size()) return arr_val[index];
        return null_val;
    }

    std::string serialize(int indent = -1, int level = 0) const {
        std::ostringstream ss;
        std::string ind = (indent >= 0) ? std::string(level * indent, ' ') : "";
        std::string nl = (indent >= 0) ? "\n" : "";
        std::string sp = (indent >= 0) ? " " : "";

        switch (type) {
        case Null: ss << "null"; break;
        case Bool: ss << (b_val ? "true" : "false"); break;
        case Number: {
            if (num_val == (int64_t)num_val) {
                ss << (int64_t)num_val;
            } else {
                ss << std::setprecision(10) << num_val;
            }
            break;
        }
        case String: {
            ss << '"';
            for (char c : str_val) {
                if (c == '"') ss << "\\\"";
                else if (c == '\\') ss << "\\\\";
                else if (c == '\b') ss << "\\b";
                else if (c == '\f') ss << "\\f";
                else if (c == '\n') ss << "\\n";
                else if (c == '\r') ss << "\\r";
                else if (c == '\t') ss << "\\t";
                else if ((unsigned char)c < 0x20) {
                    ss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << (int)(unsigned char)c << std::dec;
                } else {
                    ss << c;
                }
            }
            ss << '"';
            break;
        }
        case Array: {
            if (arr_val.empty()) { ss << "[]"; break; }
            ss << "[" << nl;
            for (size_t i = 0; i < arr_val.size(); i++) {
                if (indent >= 0) ss << std::string((level + 1) * indent, ' ');
                ss << arr_val[i].serialize(indent, level + 1);
                if (i + 1 < arr_val.size()) ss << ",";
                ss << nl;
            }
            if (indent >= 0) ss << ind;
            ss << "]";
            break;
        }
        case Object: {
            if (obj_val.empty()) { ss << "{}"; break; }
            ss << "{" << nl;
            size_t count = 0;
            for (const auto& kv : obj_val) {
                if (indent >= 0) ss << std::string((level + 1) * indent, ' ');
                ss << '"' << kv.first << "\":" << sp << kv.second.serialize(indent, level + 1);
                if (++count < obj_val.size()) ss << ",";
                ss << nl;
            }
            if (indent >= 0) ss << ind;
            ss << "}";
            break;
        }
        }
        return ss.str();
    }

    static JsonValue parse(const std::string& s) {
        size_t pos = 0;
        auto skip_ws = [&](size_t& p) {
            while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) p++;
        };
        std::function<JsonValue(size_t&)> parse_val = [&](size_t& p) -> JsonValue {
            skip_ws(p);
            if (p >= s.size()) return JsonValue();
            char c = s[p];
            if (c == 'n' && s.compare(p, 4, "null") == 0) { p += 4; return JsonValue(); }
            if (c == 't' && s.compare(p, 4, "true") == 0) { p += 4; return JsonValue(true); }
            if (c == 'f' && s.compare(p, 5, "false") == 0) { p += 5; return JsonValue(false); }
            if (c == '"') {
                p++;
                std::string res;
                while (p < s.size() && s[p] != '"') {
                    if (s[p] == '\\' && p + 1 < s.size()) {
                        p++;
                        char esc = s[p++];
                        if (esc == '"') res += '"';
                        else if (esc == '\\') res += '\\';
                        else if (esc == '/') res += '/';
                        else if (esc == 'b') res += '\b';
                        else if (esc == 'f') res += '\f';
                        else if (esc == 'n') res += '\n';
                        else if (esc == 'r') res += '\r';
                        else if (esc == 't') res += '\t';
                        else if (esc == 'u' && p + 4 <= s.size()) {
                            std::string hex = s.substr(p, 4);
                            p += 4;
                            int code = std::stoi(hex, nullptr, 16);
                            if (code < 0x80) res += (char)code;
                            else if (code < 0x800) {
                                res += (char)(0xC0 | ((code >> 6) & 0x1F));
                                res += (char)(0x80 | (code & 0x3F));
                            } else {
                                res += (char)(0xE0 | ((code >> 12) & 0x0F));
                                res += (char)(0x80 | ((code >> 6) & 0x3F));
                                res += (char)(0x80 | (code & 0x3F));
                            }
                        }
                    } else {
                        res += s[p++];
                    }
                }
                if (p < s.size()) p++;
                return JsonValue(res);
            }
            if (c == '[') {
                p++;
                JsonArray arr;
                skip_ws(p);
                if (p < s.size() && s[p] == ']') { p++; return JsonValue(arr); }
                while (p < s.size()) {
                    arr.push_back(parse_val(p));
                    skip_ws(p);
                    if (p < s.size() && s[p] == ',') { p++; continue; }
                    if (p < s.size() && s[p] == ']') { p++; break; }
                }
                return JsonValue(arr);
            }
            if (c == '{') {
                p++;
                JsonObject obj;
                skip_ws(p);
                if (p < s.size() && s[p] == '}') { p++; return JsonValue(obj); }
                while (p < s.size()) {
                    skip_ws(p);
                    if (p >= s.size() || s[p] != '"') break;
                    JsonValue key_val = parse_val(p);
                    skip_ws(p);
                    if (p < s.size() && s[p] == ':') p++;
                    JsonValue val = parse_val(p);
                    obj[key_val.str_val] = val;
                    skip_ws(p);
                    if (p < s.size() && s[p] == ',') { p++; continue; }
                    if (p < s.size() && s[p] == '}') { p++; break; }
                }
                return JsonValue(obj);
            }
            if (c == '-' || isdigit((unsigned char)c)) {
                size_t start = p;
                if (s[p] == '-') p++;
                while (p < s.size() && isdigit((unsigned char)s[p])) p++;
                if (p < s.size() && s[p] == '.') {
                    p++;
                    while (p < s.size() && isdigit((unsigned char)s[p])) p++;
                }
                if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
                    p++;
                    if (p < s.size() && (s[p] == '+' || s[p] == '-')) p++;
                    while (p < s.size() && isdigit((unsigned char)s[p])) p++;
                }
                double val = std::stod(s.substr(start, p - start));
                return JsonValue(val);
            }
            p++;
            return JsonValue();
        };

        return parse_val(pos);
    }
};

inline void JsonArray::append(const JsonValue& v) { push_back(v); }
inline bool JsonObject::contains(const std::string& key) const { return find(key) != end(); }
inline JsonValue JsonObject::value(const std::string& key, const JsonValue& def) const {
    auto it = find(key);
    return (it != end()) ? it->second : def;
}
inline JsonValue JsonObject::value(const std::string& key) const {
    return value(key, JsonValue());
}
inline std::vector<std::string> JsonObject::keys() const {
    std::vector<std::string> res;
    for (const auto& p : *this) res.push_back(p.first);
    return res;
}

class JsonDocument {
public:
    enum Format { Compact, Indented };
    static constexpr Format CompactFormat = Compact;
    static constexpr Format IndentedFormat = Indented;

    JsonValue root;
    JsonDocument() = default;
    explicit JsonDocument(const JsonValue& r) : root(r) {}
    explicit JsonDocument(const JsonObject& o) : root(o) {}
    explicit JsonDocument(const JsonArray& a) : root(a) {}

    static JsonDocument fromJson(const std::string& json_str) {
        return JsonDocument(JsonValue::parse(json_str));
    }

    JsonObject object() const { return root.toObject(); }
    JsonArray array() const { return root.toArray(); }
    void setObject(const JsonObject& o) { root = JsonValue(o); }
    void setArray(const JsonArray& a) { root = JsonValue(a); }
    bool isNull() const { return root.isNull(); }
    bool isEmpty() const { return root.isNull(); }

    JsonString toJson(Format f = Compact) const {
        return JsonString(root.serialize(f == Compact ? -1 : 2));
    }
    JsonString toJson(bool compact) const {
        return JsonString(root.serialize(compact ? -1 : 2));
    }
};
