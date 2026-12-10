#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "utf8.h"

class QByteArray : public std::string {
public:
    using std::string::string;
    QByteArray() = default;
    QByteArray(const std::string& s) : std::string(s) {}
    QByteArray(const char* s) : std::string(s ? s : "") {}
    QByteArray(const char* s, size_t n) : std::string(s, n) {}
    std::wstring toStdWString() const { return utf8_decode(*this); }
    std::string toStdString() const { return *this; }
    QByteArray toBase64() const { return *this; }
    QByteArray toHex() const { return *this; }
    static QByteArray fromStdString(const std::string& s) { return QByteArray(s); }
    static QByteArray fromHex(const QByteArray& h) { return h; }
    const char* constData() const { return c_str(); }
    const char* data() const { return c_str(); }
};

struct GenericValue {
    enum class Type {
        Null,
        Bool,
        Int,
        Int64,
        Float,
        Double,
        String,
        WString,
        List
    };

    Type type = Type::Null;
    bool b_val = false;
    int64_t i_val = 0;
    double d_val = 0.0;
    std::string s_val;
    std::wstring ws_val;
    std::vector<GenericValue> list_val;

    GenericValue() : type(Type::Null) {}
    GenericValue(bool v) : type(Type::Bool), b_val(v) {}
    GenericValue(int v) : type(Type::Int), i_val(v) {}
    GenericValue(unsigned int v) : type(Type::Int), i_val(v) {}
    GenericValue(int64_t v) : type(Type::Int64), i_val(v) {}
    GenericValue(float v) : type(Type::Float), d_val(v) {}
    GenericValue(double v) : type(Type::Double), d_val(v) {}
    GenericValue(const char* v) : type(Type::String), s_val(v ? v : "") {}
    GenericValue(const std::string& v) : type(Type::String), s_val(v) {}
    GenericValue(const std::wstring& v) : type(Type::WString), ws_val(v) {}
    GenericValue(const std::vector<GenericValue>& v) : type(Type::List), list_val(v) {}
    GenericValue(const class QString& s);

    bool isNull() const { return type == Type::Null; }
    bool isValid() const { return type != Type::Null; }

    template<typename T>
    bool canConvert() const { return true; }

    int toInt(bool* ok = nullptr) const {
        if (ok) *ok = true;
        if (type == Type::Int || type == Type::Int64) return static_cast<int>(i_val);
        if (type == Type::Float || type == Type::Double) return static_cast<int>(d_val);
        if (type == Type::String && !s_val.empty()) {
            try { return std::stoi(s_val); } catch (...) { if (ok) *ok = false; }
        }
        return 0;
    }

    unsigned int toUInt(bool* ok = nullptr) const {
        return static_cast<unsigned int>(toInt(ok));
    }

    float toFloat(bool* ok = nullptr) const {
        if (ok) *ok = true;
        if (type == Type::Float || type == Type::Double) return static_cast<float>(d_val);
        if (type == Type::Int || type == Type::Int64) return static_cast<float>(i_val);
        if (type == Type::String && !s_val.empty()) {
            try { return std::stof(s_val); } catch (...) { if (ok) *ok = false; }
        }
        return 0.0f;
    }

    double toDouble(bool* ok = nullptr) const {
        if (ok) *ok = true;
        if (type == Type::Float || type == Type::Double) return d_val;
        if (type == Type::Int || type == Type::Int64) return static_cast<double>(i_val);
        if (type == Type::String && !s_val.empty()) {
            try { return std::stod(s_val); } catch (...) { if (ok) *ok = false; }
        }
        return 0.0;
    }

    QByteArray toString() const {
        if (type == Type::String) return QByteArray(s_val);
        if (type == Type::WString) return QByteArray(utf8_encode(ws_val));
        if (type == Type::Int || type == Type::Int64) return QByteArray(std::to_string(i_val));
        if (type == Type::Float || type == Type::Double) return QByteArray(std::to_string(d_val));
        if (type == Type::Bool) return QByteArray(b_val ? "true" : "false");
        return QByteArray();
    }

    std::wstring toStdWString() const {
        if (type == Type::WString) return ws_val;
        if (type == Type::String) return utf8_decode(s_val);
        return utf8_decode(toString());
    }

    std::vector<GenericValue> toList() const {
        if (type == Type::List) return list_val;
        if (type != Type::Null) return { *this };
        return {};
    }

    GenericValue& operator<<(const GenericValue& other) {
        if (type != Type::List) {
            std::vector<GenericValue> old_items;
            if (type != Type::Null) old_items.push_back(*this);
            type = Type::List;
            list_val = std::move(old_items);
        }
        list_val.push_back(other);
        return *this;
    }
};

using GenericList = std::vector<GenericValue>;
