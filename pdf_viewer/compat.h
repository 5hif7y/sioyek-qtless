#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <map>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <regex.h>
#include <iostream>
#include <cwctype>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/inotify.h>
#include <SDL2/SDL.h>

#include "utf8.h"
#include "simple_json.h"
#include "generic_value.h"
#include "RunGuard.h"

struct RawPixmap;
struct QPainterBackend;
bool save_raw_pixmap_to_png(const RawPixmap& pm, const std::string& path);
void draw_raw_pixmap_via_backend(QPainterBackend* backend, const RawPixmap& pm,
                                 float x, float y, float w, float h, float alpha,
                                 int vw, int vh);

#ifndef SIOYEK_QT6
#define SIOYEK_QT6 1
#endif

// The platform macros that Qt would define. main.cpp selects its path setup
// with #ifdef Q_OS_LINUX, so without this the whole Linux branch -- including
// LINUX_STANDARD_PATHS -- is dead code and the app looks for its shaders and
// configuration next to the binary instead of in /usr/share/sioyek and /etc/sioyek.
#if defined(__linux__) && !defined(Q_OS_LINUX)
#define Q_OS_LINUX 1
#endif

using qint64 = int64_t;
using qreal = double;

template<typename T, typename U>
auto qMax(const T& a, const U& b) { return std::max<std::common_type_t<T, U>>(a, b); }
template<typename T, typename U>
auto qMin(const T& a, const U& b) { return std::min<std::common_type_t<T, U>>(a, b); }

#ifndef QT_VERSION_CHECK
#define QT_VERSION_CHECK(major, minor, patch) ((major<<16)|(minor<<8)|(patch))
#endif
#ifndef QT_VERSION
#define QT_VERSION QT_VERSION_CHECK(6, 6, 0)
#endif
#ifndef Q_OBJECT
#define Q_OBJECT
#endif
#ifndef Q_INVOKABLE
#define Q_INVOKABLE
#endif
#ifndef slots
#define slots
#endif
#ifndef signals
#define signals public
#endif
#ifndef emit
#define emit
#endif

using quintptr = uintptr_t;

template<typename T>
using QVector = std::vector<T>;

// Forward compatibility types replacing Qt
struct QChar {
    wchar_t c = 0;
    QChar() = default;
    QChar(char ch) : c(static_cast<unsigned char>(ch)) {}
    QChar(wchar_t wch) : c(wch) {}
    QChar(int i) : c(static_cast<wchar_t>(i)) {}
    operator wchar_t() const { return c; }
    wchar_t unicode() const { return c; }
    bool isSpace() const { return std::iswspace(c); }
    bool isLetterOrNumber() const { return std::iswalnum(c); }
    bool isDigit() const { return std::iswdigit(c); }
};

class QStringList;
class QRegularExpression;

class QString {
    std::wstring d;
public:
    QString() = default;
    QString(const QString&) = default;
    QString(QString&&) = default;
    QString& operator=(const QString&) = default;
    QString& operator=(QString&&) = default;
    QString(const char* s) { if (s) d = utf8_decode(s); }
    QString(const std::string& s) : d(utf8_decode(s)) {}
    QString(const wchar_t* s) { if (s) d = s; }
    QString(const std::wstring& s) : d(s) {}
    QString(QChar qc) : d(1, qc.c) {}

    static QString fromStdString(const std::string& s) { return QString(s); }
    static QString fromStdWString(const std::wstring& s) { return QString(s); }
    static QString fromUtf8(const QByteArray& ba) { return QString(ba.toStdString()); }
    static QString fromUtf8(const char* data, int size = -1) {
        if (!data) return QString();
        if (size < 0) return QString(data);
        return QString(std::string(data, size));
    }
    static QString number(int n) { return QString(std::to_wstring(n)); }
    static QString number(unsigned int n) { return QString(std::to_wstring(n)); }
    static QString number(long n) { return QString(std::to_wstring(n)); }
    static QString number(unsigned long n) { return QString(std::to_wstring(n)); }
    static QString number(long long n) { return QString(std::to_wstring(n)); }
    static QString number(unsigned long long n) { return QString(std::to_wstring(n)); }
    static QString number(float n) { return QString(std::to_wstring(n)); }
    static QString number(double n) { return QString(std::to_wstring(n)); }

    std::string toStdString() const { return utf8_encode(d); }
    std::wstring toStdWString() const { return d; }
    QByteArray toUtf8() const { return QByteArray(utf8_encode(d)); }
    operator std::string() const { return toStdString(); }
    operator std::wstring() const { return toStdWString(); }
    operator JsonValue() const { return JsonValue(toStdString()); }

    int size() const { return static_cast<int>(d.size()); }
    int length() const { return static_cast<int>(d.size()); }
    bool isEmpty() const { return d.empty(); }
    void clear() { d.clear(); }
    void chop(int n) {
        if (n >= (int)d.size()) d.clear();
        else if (n > 0) d.resize(d.size() - n);
    }

    void push_back(QChar c) { d.push_back(c.c); }
    void push_back(wchar_t c) { d.push_back(c); }
    void push_back(char c) { d.push_back(static_cast<unsigned char>(c)); }

    QChar operator[](int idx) const { return (idx >= 0 && idx < (int)d.size()) ? QChar(d[idx]) : QChar(0); }
    QChar at(int idx) const { return operator[](idx); }

    int indexOf(QChar c, int from = 0) const {
        auto pos = d.find(c.c, from);
        return pos == std::wstring::npos ? -1 : static_cast<int>(pos);
    }
    int indexOf(const QString& sub, int from = 0) const {
        auto pos = d.find(sub.d, from);
        return pos == std::wstring::npos ? -1 : static_cast<int>(pos);
    }
    int indexOf(const QRegularExpression& rx, int from = 0) const;

    int lastIndexOf(QChar c, int from = -1) const {
        auto pos = d.rfind(c.c, from == -1 ? std::wstring::npos : from);
        return pos == std::wstring::npos ? -1 : static_cast<int>(pos);
    }
    int lastIndexOf(const QString& sub, int from = -1) const {
        auto pos = d.rfind(sub.d, from == -1 ? std::wstring::npos : from);
        return pos == std::wstring::npos ? -1 : static_cast<int>(pos);
    }
    int lastIndexOf(const QRegularExpression& rx, int from = -1) const;

    bool contains(const QString& s) const { return indexOf(s) != -1; }
    bool contains(const QRegularExpression& rx) const;

    QString mid(int position, int n = -1) const {
        if (position < 0 || position >= (int)d.size()) return QString();
        if (n < 0) return QString(d.substr(position));
        return QString(d.substr(position, n));
    }

    QString left(int n) const { return mid(0, n); }
    QString right(int n) const {
        if (n <= 0) return QString();
        if (n >= (int)d.size()) return *this;
        return QString(d.substr(d.size() - n));
    }

    bool startsWith(const QString& s) const {
        if (s.size() > size()) return false;
        return d.compare(0, s.size(), s.d) == 0;
    }
    bool endsWith(const QString& s) const {
        if (s.size() > size()) return false;
        return d.compare(size() - s.size(), s.size(), s.d) == 0;
    }
    bool endsWith(const char* s) const {
        return endsWith(QString(s));
    }

    QString& replace(const QString& before, const QString& after) {
        std::wstring b = before.toStdWString();
        std::wstring a = after.toStdWString();
        if (b.empty()) return *this;
        size_t pos = 0;
        while ((pos = d.find(b, pos)) != std::wstring::npos) {
            d.replace(pos, b.length(), a);
            pos += a.length();
        }
        return *this;
    }
    QString& replace(const char* before, const char* after) {
        return replace(QString(before), QString(after));
    }
    QString& replace(const char* before, const QString& after) {
        return replace(QString(before), after);
    }
    QString& replace(const QString& before, const char* after) {
        return replace(before, QString(after));
    }
    QString& replace(const QString& before, int val) {
        return replace(before, QString::number(val));
    }
    QString& replace(const char* before, int val) {
        return replace(QString(before), QString::number(val));
    }
    QString& replace(const char* before, double val) {
        return replace(QString(before), QString::number(val));
    }

    template<typename T>
    static std::wstring arg_to_wstring(const T& val) {
        using D = std::decay_t<T>;
        if constexpr (std::is_same_v<D, QString>) {
            return val.toStdWString();
        } else if constexpr (std::is_same_v<D, std::wstring>) {
            return val;
        } else if constexpr (std::is_same_v<D, const wchar_t*> || std::is_same_v<D, wchar_t*>) {
            return val ? std::wstring(val) : std::wstring();
        } else if constexpr (std::is_same_v<D, std::string>) {
            return utf8_decode(val);
        } else if constexpr (std::is_same_v<D, const char*> || std::is_same_v<D, char*>) {
            return val ? utf8_decode(val) : std::wstring();
        } else if constexpr (std::is_same_v<D, char> || std::is_same_v<D, wchar_t>) {
            return std::wstring(1, static_cast<wchar_t>(val));
        } else if constexpr (std::is_arithmetic_v<D>) {
            return QString::number(val).toStdWString();
        } else {
            return QString(val).toStdWString();
        }
    }

    QString arg_multi(const std::vector<std::wstring>& vals) const {
        if (vals.empty()) return *this;

        // Collect all distinct placeholder numbers %1..%99 in ascending order (Qt semantics)
        std::vector<int> nums;
        for (size_t i = 0; i < d.size(); ++i) {
            if (d[i] == L'%' && i + 1 < d.size() && d[i + 1] >= L'0' && d[i + 1] <= L'9') {
                int num = d[i + 1] - L'0';
                size_t step = 1;
                if (i + 2 < d.size() && d[i + 2] >= L'0' && d[i + 2] <= L'9') {
                    num = num * 10 + (d[i + 2] - L'0');
                    step = 2;
                }
                if (num >= 1) {
                    if (std::find(nums.begin(), nums.end(), num) == nums.end()) {
                        nums.push_back(num);
                    }
                }
                i += step;
            }
        }
        if (nums.empty()) return *this;
        std::sort(nums.begin(), nums.end());

        std::map<int, std::wstring> repl;
        size_t count = std::min(nums.size(), vals.size());
        for (size_t i = 0; i < count; ++i) {
            repl[nums[i]] = vals[i];
        }

        std::wstring out;
        out.reserve(d.size() + 32);
        for (size_t i = 0; i < d.size(); ++i) {
            if (d[i] == L'%' && i + 1 < d.size() && d[i + 1] >= L'0' && d[i + 1] <= L'9') {
                int num = d[i + 1] - L'0';
                size_t step = 1;
                if (i + 2 < d.size() && d[i + 2] >= L'0' && d[i + 2] <= L'9') {
                    int num2 = num * 10 + (d[i + 2] - L'0');
                    if (repl.count(num2)) {
                        num = num2;
                        step = 2;
                    } else if (!repl.count(num)) {
                        num = num2;
                        step = 2;
                    }
                }
                auto it = repl.find(num);
                if (it != repl.end()) {
                    out += it->second;
                    i += step;
                    continue;
                }
            }
            out.push_back(d[i]);
        }
        return QString(out);
    }

    template<typename T, typename... Args>
    QString arg(T&& first, Args&&... rest) const {
        std::vector<std::wstring> vals;
        vals.reserve(1 + sizeof...(Args));
        vals.push_back(arg_to_wstring(std::forward<T>(first)));
        (vals.push_back(arg_to_wstring(std::forward<Args>(rest))), ...);
        return arg_multi(vals);
    }

    QString trimmed() const {
        int start = 0;
        while (start < (int)d.size() && std::iswspace(d[start])) start++;
        int end = (int)d.size() - 1;
        while (end >= start && std::iswspace(d[end])) end--;
        return (start <= end) ? QString(d.substr(start, end - start + 1)) : QString();
    }

    int toInt(bool* ok = nullptr) const {
        try {
            size_t idx = 0;
            int v = std::stoi(d, &idx);
            if (ok) *ok = (idx == d.size());
            return v;
        } catch (...) {
            if (ok) *ok = false;
            return 0;
        }
    }

    float toFloat(bool* ok = nullptr) const {
        try {
            size_t idx = 0;
            float v = std::stof(d, &idx);
            if (ok) *ok = (idx == d.size());
            return v;
        } catch (...) {
            if (ok) *ok = false;
            return 0.0f;
        }
    }

    double toDouble(bool* ok = nullptr) const {
        try {
            size_t idx = 0;
            double v = std::stod(d, &idx);
            if (ok) *ok = (idx == d.size());
            return v;
        } catch (...) {
            if (ok) *ok = false;
            return 0.0;
        }
    }

    QString toLower() const {
        std::wstring res = d;
        for (auto& ch : res) ch = std::towlower(ch);
        return QString(res);
    }

    QString toUpper() const {
        std::wstring res = d;
        for (auto& ch : res) ch = std::towupper(ch);
        return QString(res);
    }

    QStringList split(QChar sep) const;
    QStringList split(const QString& sep) const;
    QStringList split(const char* sep) const;
    QStringList split(const QRegularExpression& rx, int behavior = 0) const;

    bool operator==(const QString& o) const { return d == o.d; }
    bool operator!=(const QString& o) const { return d != o.d; }
    bool operator<(const QString& o) const { return d < o.d; }
    QString operator+(const QString& o) const { return QString(d + o.d); }
    QString& operator+=(const QString& o) { d += o.d; return *this; }
    QString& operator+=(QChar c) { d += c.c; return *this; }
    QString& operator+=(char c) { d += static_cast<unsigned char>(c); return *this; }
};

inline QString operator+(const char* lhs, const QString& rhs) {
    return QString(lhs) + rhs;
}
inline QString operator+(const QString& lhs, const char* rhs) {
    return lhs + QString(rhs);
}
inline QString operator+(char lhs, const QString& rhs) {
    return QString(QChar(lhs)) + rhs;
}
inline QString operator+(const QString& lhs, char rhs) {
    return lhs + QString(QChar(rhs));
}
inline QString operator+(const QString& lhs, QChar rhs) {
    return lhs + QString(rhs);
}
inline QString operator+(QChar lhs, const QString& rhs) {
    return QString(lhs) + rhs;
}

class QStringList : public std::vector<QString> {
public:
    using std::vector<QString>::vector;
    QStringList() = default;
    QStringList(const std::vector<std::string>& vec) {
        for (const auto& s : vec) push_back(QString::fromStdString(s));
    }
    QStringList(const std::vector<std::wstring>& vec) {
        for (const auto& s : vec) push_back(QString::fromStdWString(s));
    }
    template<typename T>
    static QStringList fromVector(const std::vector<T>& vec) {
        QStringList res;
        for (const auto& item : vec) res.push_back(QString(item));
        return res;
    }
    QStringList sliced(int start) const {
        if (start >= (int)size()) return QStringList();
        return QStringList(begin() + start, end());
    }
    int size() const { return static_cast<int>(std::vector<QString>::size()); }
    const QString& at(int idx) const { return (*this)[idx]; }
    QString& at(int idx) { return (*this)[idx]; }
    void append(const QString& s) { push_back(s); }
    QStringList& operator<<(const QString& s) & {
        push_back(s);
        return *this;
    }
    QStringList&& operator<<(const QString& s) && {
        push_back(s);
        return std::move(*this);
    }
    bool contains(const QString& s) const {
        return std::find(begin(), end(), s) != end();
    }
    QString join(const QString& sep) const {
        QString res;
        for (size_t i = 0; i < size(); i++) {
            if (i > 0) res += sep;
            res += (*this)[i];
        }
        return res;
    }
    std::vector<std::string> toStdStringList() const {
        std::vector<std::string> res;
        for (const auto& s : *this) res.push_back(s.toStdString());
        return res;
    }
    void pop_front() { if (!this->empty()) this->erase(this->begin()); }
    void replace(size_t i, const QString& s) { if (i < this->size()) (*this)[i] = s; }
    QString takeFirst() {
        if (this->empty()) return QString();
        QString s = this->front();
        this->erase(this->begin());
        return s;
    }
    QStringList mid(int pos, int len = -1) const {
        QStringList res;
        int sz = static_cast<int>(this->size());
        if (pos >= sz) return res;
        int end = (len < 0 || pos + len > sz) ? sz : pos + len;
        for (int i = pos; i < end; ++i) res.push_back((*this)[i]);
        return res;
    }
    int indexOf(const QString& s) const {
        for (size_t i = 0; i < size(); ++i) {
            if ((*this)[i] == s) return static_cast<int>(i);
        }
        return -1;
    }
    operator std::vector<std::string>() const {
        return toStdStringList();
    }
    operator std::vector<std::wstring>() const {
        std::vector<std::wstring> res;
        for (const auto& s : *this) res.push_back(s.toStdWString());
        return res;
    }
    const QString& first() const { static QString empty; return this->empty() ? empty : this->front(); }
    QString& first() { static QString empty; return this->empty() ? empty : this->front(); }
    const QString& back() const { static QString empty; return this->empty() ? empty : std::vector<QString>::back(); }
    QString& back() { static QString empty; return this->empty() ? empty : std::vector<QString>::back(); }
};

inline QStringList QString::split(QChar sep) const {
    QStringList res;
    size_t start = 0;
    while (start <= d.size()) {
        auto next = d.find(sep.c, start);
        if (next == std::wstring::npos) {
            res.push_back(QString(d.substr(start)));
            break;
        }
        res.push_back(QString(d.substr(start, next - start)));
        start = next + 1;
    }
    return res;
}

inline QStringList QString::split(const QString& sep) const {
    QStringList res;
    if (sep.isEmpty()) { res.push_back(*this); return res; }
    size_t start = 0;
    while (start <= d.size()) {
        auto next = d.find(sep.d, start);
        if (next == std::wstring::npos) {
            res.push_back(QString(d.substr(start)));
            break;
        }
        res.push_back(QString(d.substr(start, next - start)));
        start = next + sep.size();
    }
    return res;
}

inline QStringList QString::split(const char* sep) const {
    return split(QString(sep));
}

class QRegularExpression {
public:
    std::string pat;
    explicit QRegularExpression(const char* p = "") : pat(p ? p : "") {}
    explicit QRegularExpression(const QString& p) : pat(p.toStdString()) {}
    QString pattern() const { return QString::fromStdString(pat); }
};

inline QStringList QString::split(const QRegularExpression& rx, int behavior) const {
    QStringList res;
    if (rx.pat.empty() || rx.pat == "\\s" || rx.pat == "\\s+") {
        std::wistringstream iss(d);
        std::wstring token;
        while (iss >> token) {
            res.push_back(QString::fromStdWString(token));
        }
        return res;
    }
    std::string utf8 = toStdString();
    regex_t re;
    if (regcomp(&re, rx.pat.c_str(), REG_EXTENDED) != 0) {
        std::wistringstream iss(d);
        std::wstring token;
        while (iss >> token) {
            res.push_back(QString::fromStdWString(token));
        }
        return res;
    }
    size_t pos = 0;
    regmatch_t m;
    while (pos <= utf8.size() && regexec(&re, utf8.c_str() + pos, 1, &m, 0) == 0) {
        std::string part = utf8.substr(pos, static_cast<size_t>(m.rm_so));
        if (behavior == 0 || !part.empty()) {
            res.push_back(QString::fromStdString(part));
        }
        size_t adv = static_cast<size_t>(m.rm_eo);
        if (adv == 0) {
            if (pos >= utf8.size()) break;
            pos += 1;
        } else {
            pos += adv;
        }
    }
    if (pos <= utf8.size()) {
        std::string tail = utf8.substr(pos);
        if (behavior == 0 || !tail.empty()) {
            res.push_back(QString::fromStdString(tail));
        }
    }
    regfree(&re);
    return res;
}

inline int QString::indexOf(const QRegularExpression& rx, int from) const {
    if (from < 0) from = 0;
    if (rx.pat == "\\s") {
        for (int i = from; i < (int)d.size(); i++) {
            if (std::iswspace(d[i])) return i;
        }
        return -1;
    }
    if (rx.pat == "\\S") {
        for (int i = from; i < (int)d.size(); i++) {
            if (!std::iswspace(d[i])) return i;
        }
        return -1;
    }
    return -1;
}

inline int QString::lastIndexOf(const QRegularExpression& rx, int from) const {
    int start = (from < 0 || from >= (int)d.size()) ? ((int)d.size() - 1) : from;
    if (rx.pat == "\\s") {
        for (int i = start; i >= 0; i--) {
            if (std::iswspace(d[i])) return i;
        }
        return -1;
    }
    if (rx.pat == "\\S") {
        for (int i = start; i >= 0; i--) {
            if (!std::iswspace(d[i])) return i;
        }
        return -1;
    }
    return -1;
}

inline bool QString::contains(const QRegularExpression& rx) const {
    return indexOf(rx) != -1;
}

inline std::string operator+(const std::string& a, const QString& b) {
    return a + b.toStdString();
}

struct QPointF {
    float xp = 0.0f, yp = 0.0f;
    QPointF() = default;
    QPointF(float x, float y) : xp(x), yp(y) {}
    float x() const { return xp; }
    float y() const { return yp; }
    QPointF& operator+=(const QPointF& o) { xp += o.xp; yp += o.yp; return *this; }
    QPointF operator+(const QPointF& o) const { return QPointF(xp + o.xp, yp + o.yp); }
    QPointF operator-(const QPointF& o) const { return QPointF(xp - o.xp, yp - o.yp); }
    QPointF operator/(float f) const { return QPointF(xp / f, yp / f); }
    QPointF operator/(size_t f) const { return QPointF(xp / static_cast<float>(f), yp / static_cast<float>(f)); }
    QPointF operator*(float f) const { return QPointF(xp * f, yp * f); }
    static float dotProduct(const QPointF& p1, const QPointF& p2) {
        return p1.xp * p2.xp + p1.yp * p2.yp;
    }
};
inline QPointF operator*(float f, const QPointF& p) { return p * f; }

struct QPoint {
    int xp = 0;
    int yp = 0;
    QPoint() = default;
    QPoint(int x, int y) : xp(x), yp(y) {}
    int x() const { return xp; }
    int y() const { return yp; }
    void setX(int x) { xp = x; }
    void setY(int y) { yp = y; }
    int manhattanLength() const { return std::abs(xp) + std::abs(yp); }
    QPointF toPointF() const { return QPointF(static_cast<float>(xp), static_cast<float>(yp)); }
    bool operator==(const QPoint& o) const { return xp == o.xp && yp == o.yp; }
    bool operator!=(const QPoint& o) const { return !(*this == o); }
};

inline QPoint operator+(const QPoint& a, const QPoint& b) { return QPoint(a.x() + b.x(), a.y() + b.y()); }
inline QPoint operator-(const QPoint& a, const QPoint& b) { return QPoint(a.x() - b.x(), a.y() - b.y()); }

struct QSize {
    int wp = 0, hp = 0;
    QSize() = default;
    QSize(int w, int h) : wp(w), hp(h) {}
    int width() const { return wp; }
    int height() const { return hp; }
    bool operator==(const QSize& o) const { return wp == o.wp && hp == o.hp; }
    bool operator!=(const QSize& o) const { return !(*this == o); }
};

struct QRect {
    int xp = 0, yp = 0, wp = 0, hp = 0;
    QRect() = default;
    QRect(int x, int y, int w, int h) : xp(x), yp(y), wp(w), hp(h) {}
    QRect(const QPoint& p, const QSize& s) : xp(p.x()), yp(p.y()), wp(s.width()), hp(s.height()) {}
    template<typename RectT>
    QRect(const RectT& r) : xp(r.x0), yp(r.y0), wp(r.x1 - r.x0), hp(r.y1 - r.y0) {}
    int x() const { return xp; }
    int y() const { return yp; }
    int width() const { return wp; }
    int height() const { return hp; }
    QSize size() const { return QSize(wp, hp); }
    QRect adjusted(int dx1, int dy1, int dx2, int dy2) const {
        return QRect(xp + dx1, yp + dy1, wp + (dx2 - dx1), hp + (dy2 - dy1));
    }
    QRect intersected(const QRect& other) const {
        int x1 = std::max(xp, other.xp);
        int y1 = std::max(yp, other.yp);
        int x2 = std::min(xp + wp, other.xp + other.wp);
        int y2 = std::min(yp + hp, other.yp + other.hp);
        if (x2 < x1 || y2 < y1) return QRect();
        return QRect(x1, y1, x2 - x1, y2 - y1);
    }
    bool contains(const QPoint& p) const {
        return p.x() >= xp && p.x() <= xp + wp && p.y() >= yp && p.y() <= yp + hp;
    }
    bool contains(int x, int y) const {
        return contains(QPoint(x, y));
    }
};

struct QRegion {
    QRect r;
    QRegion() = default;
    QRegion(const QRect& rect) : r(rect) {}
};

struct QDateTime {
    int64_t ms = 0;
    QDateTime() : ms(0) {}
    explicit QDateTime(int64_t m) : ms(m) {}
    QDateTime(const std::string& s) : ms(parse_iso_ms(s)) {}
    QDateTime(const QString& s) : ms(parse_iso_ms(s.toStdString())) {}

    static int64_t parse_iso_ms(const std::string& s) {
        int y = 0, mon = 0, day = 0, h = 0, min = 0, sec = 0, msec = 0;
        int matched = std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d.%d", &y, &mon, &day, &h, &min, &sec, &msec);
        if (matched < 6) {
            matched = std::sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &y, &mon, &day, &h, &min, &sec);
            msec = 0;
        }
        if (matched < 6) return 0;
        struct tm tm_val{};
        tm_val.tm_year = y - 1900;
        tm_val.tm_mon = mon - 1;
        tm_val.tm_mday = day;
        tm_val.tm_hour = h;
        tm_val.tm_min = min;
        tm_val.tm_sec = sec;
        time_t t = timegm(&tm_val);
        return static_cast<int64_t>(t) * 1000 + msec;
    }

    static QDateTime currentDateTime() {
        auto now = std::chrono::system_clock::now();
        int64_t m = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        return QDateTime(m);
    }
    static qint64 currentMSecsSinceEpoch() {
        auto now = std::chrono::system_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    }

    static QDateTime fromString(const QString& s, int = 0) {
        int64_t parsed = parse_iso_ms(s.toStdString());
        return parsed != 0 ? QDateTime(parsed) : currentDateTime();
    }
    static QDateTime fromString(const std::string& s, int = 0) {
        int64_t parsed = parse_iso_ms(s);
        return parsed != 0 ? QDateTime(parsed) : currentDateTime();
    }

    std::string to_iso_string() const {
        time_t secs = static_cast<time_t>(ms / 1000);
        int rem_ms = static_cast<int>(ms % 1000);
        if (rem_ms < 0) { rem_ms += 1000; secs -= 1; }
        struct tm tm_val{};
        gmtime_r(&secs, &tm_val);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                      tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
                      tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec, rem_ms);
        return std::string(buf);
    }

    QString toString(int = 0) const {
        return QString::fromStdString(to_iso_string());
    }
    operator std::string() const {
        return to_iso_string();
    }

    QDateTime addSecs(int secs) const {
        return QDateTime(ms + static_cast<int64_t>(secs) * 1000);
    }

    int64_t msecsTo(const QDateTime& other) const {
        return other.ms - ms;
    }

    int64_t secsTo(const QDateTime& other) const {
        return (other.ms - ms) / 1000;
    }

    int64_t toMSecsSinceEpoch() const {
        return ms;
    }

    bool operator<(const QDateTime& o) const { return ms < o.ms; }
    bool operator>(const QDateTime& o) const { return ms > o.ms; }
    bool operator==(const QDateTime& o) const { return ms == o.ms; }
};

class QEvent {
public:
    enum Type {
        None, Gesture, KeyPress, KeyRelease, MouseButtonPress, MouseButtonRelease, MouseMove,
        TabletMove, TabletPress, TabletRelease, TabletEnterProximity, TabletLeaveProximity,
        TouchBegin, TouchUpdate, TouchEnd, TouchCancel,
        WindowActivate, WindowDeactivate, WindowStateChange, ThemeChange, InputMethod
    };
    Type t = None;
    QEvent(Type type = None) : t(type) {}
    virtual ~QEvent() = default;
    Type type() const { return t; }
    void accept() {}
    void ignore() {}
};

class QInputMethodEvent : public QEvent {
public:
    QInputMethodEvent() : QEvent(InputMethod) {}
    QString commitString() const { return QString(); }
    QString preeditString() const { return QString(); }
};

namespace Qt {
    enum KeyboardModifier {
        NoModifier = 0x00000000,
        ShiftModifier = 0x02000000,
        ControlModifier = 0x04000000,
        AltModifier = 0x08000000,
        MetaModifier = 0x10000000,
        KeypadModifier = 0x20000000
    };
    enum CaseSensitivity { CaseInsensitive, CaseSensitive };
    enum ApplicationAttribute { AA_ShareOpenGLContexts = 0 };
}

struct QModifierFlags {
    int flags = 0;
    QModifierFlags(int f = 0) : flags(f) {}
    bool testFlag(Qt::KeyboardModifier m) const {
        if (flags != 0) {
            return (flags & static_cast<int>(m)) != 0;
        }
        SDL_Keymod mod = SDL_GetModState();
        if (m == Qt::ControlModifier) return (mod & KMOD_CTRL) != 0;
        if (m == Qt::ShiftModifier) return (mod & KMOD_SHIFT) != 0;
        if (m == Qt::AltModifier) return (mod & KMOD_ALT) != 0;
        if (m == Qt::MetaModifier) return (mod & KMOD_GUI) != 0;
        return false;
    }
    operator int() const { return flags; }
    int operator&(int m) const { return flags & m; }
    int operator&(Qt::KeyboardModifier m) const { return flags & static_cast<int>(m); }
};

namespace Qt {
    using KeyboardModifiers = QModifierFlags;
}

struct QKeyEvent : public QEvent {
    int key_code = 0;
    std::wstring text_str;
    bool is_shift = false;
    bool is_ctrl = false;
    bool is_alt = false;
    bool is_cmd = false;

    QKeyEvent(int k = 0, const std::wstring& txt = L"", bool s = false, bool c = false, bool a = false, bool cmd = false)
        : QEvent(KeyPress), key_code(k), text_str(txt), is_shift(s), is_ctrl(c), is_alt(a), is_cmd(cmd) {}
    QKeyEvent(Type type, int key, int mods = 0) : QEvent(type), key_code(key) {
        if (mods & static_cast<int>(Qt::ShiftModifier)) is_shift = true;
        if (mods & static_cast<int>(Qt::ControlModifier)) is_ctrl = true;
        if (mods & static_cast<int>(Qt::AltModifier)) is_alt = true;
        if (mods & static_cast<int>(Qt::MetaModifier)) is_cmd = true;
    }
    QKeyEvent(Type type, int key, Qt::KeyboardModifier mod) : QKeyEvent(type, key, static_cast<int>(mod)) {}
    QKeyEvent* clone() const { return new QKeyEvent(*this); }
    int key() const { return key_code; }
    QString text() const { return QString(text_str); }
    bool isAutoRepeat() const { return false; }
    QModifierFlags modifiers() const {
        int m = 0;
        if (is_shift) m |= static_cast<int>(Qt::ShiftModifier);
        if (is_ctrl)  m |= static_cast<int>(Qt::ControlModifier);
        if (is_alt)   m |= static_cast<int>(Qt::AltModifier);
        if (is_cmd)   m |= static_cast<int>(Qt::MetaModifier);
        return QModifierFlags(m);
    }
};

inline bool should_trigger_delete(const QKeyEvent* key_event) {
    return key_event && key_event->key() == 127; // SDLK_DELETE or Qt::Key_Delete
}

inline bool is_platform_meta_pressed(const QKeyEvent* kevent) {
#ifdef __APPLE__
    return kevent->is_cmd;
#else
    return kevent->is_ctrl;
#endif
}
inline bool is_platform_control_pressed(const QKeyEvent* kevent) {
#ifdef __APPLE__
    return kevent->is_ctrl;
#else
    return kevent->is_cmd;
#endif
}

namespace Qt {
    enum Key {
        Key_Back = 0x01000061,
        Key_Escape = SDLK_ESCAPE,
        Key_Tab = SDLK_TAB,
        Key_Backtab = SDLK_TAB,
        Key_Backspace = SDLK_BACKSPACE,
        Key_Return = SDLK_RETURN,
        Key_Enter = SDLK_KP_ENTER,
        Key_Insert = SDLK_INSERT,
        Key_Delete = SDLK_DELETE,
        Key_Pause = SDLK_PAUSE,
        Key_Print = SDLK_PRINTSCREEN,
        Key_Home = SDLK_HOME,
        Key_End = SDLK_END,
        Key_Left = SDLK_LEFT,
        Key_Up = SDLK_UP,
        Key_Right = SDLK_RIGHT,
        Key_Down = SDLK_DOWN,
        Key_PageUp = SDLK_PAGEUP,
        Key_PageDown = SDLK_PAGEDOWN,
        Key_Shift = SDLK_LSHIFT,
        Key_Control = SDLK_LCTRL,
        Key_Alt = SDLK_LALT,
        Key_Meta = SDLK_LGUI,
        Key_Space = SDLK_SPACE,
        Key_0 = '0',
        Key_1 = '1',
        Key_2 = '2',
        Key_3 = '3',
        Key_4 = '4',
        Key_5 = '5',
        Key_6 = '6',
        Key_7 = '7',
        Key_8 = '8',
        Key_9 = '9',
        Key_A = 'a',
        Key_B = 'b',
        Key_C = 'c',
        Key_D = 'd',
        Key_E = 'e',
        Key_F = 'f',
        Key_G = 'g',
        Key_H = 'h',
        Key_I = 'i',
        Key_J = 'j',
        Key_K = 'k',
        Key_L = 'l',
        Key_M = 'm',
        Key_N = 'n',
        Key_O = 'o',
        Key_P = 'p',
        Key_Q = 'q',
        Key_R = 'r',
        Key_S = 's',
        Key_T = 't',
        Key_U = 'u',
        Key_V = 'v',
        Key_W = 'w',
        Key_X = 'x',
        Key_Y = 'y',
        Key_Z = 'z',
        Key_F1 = SDLK_F1,
        Key_F2 = SDLK_F2,
        Key_F3 = SDLK_F3,
        Key_F4 = SDLK_F4,
        Key_F5 = SDLK_F5,
        Key_F6 = SDLK_F6,
        Key_F7 = SDLK_F7,
        Key_F8 = SDLK_F8,
        Key_F9 = SDLK_F9,
        Key_F10 = SDLK_F10,
        Key_F11 = SDLK_F11,
        Key_F12 = SDLK_F12,
        Key_F13 = SDLK_F12 + 1,
        Key_F14 = SDLK_F12 + 2,
        Key_F15 = SDLK_F12 + 3,
        Key_F16 = SDLK_F12 + 4,
        Key_F17 = SDLK_F12 + 5,
        Key_F18 = SDLK_F12 + 6,
        Key_F19 = SDLK_F12 + 7,
        Key_F20 = SDLK_F12 + 8,
        Key_F21 = SDLK_F12 + 9,
        Key_F22 = SDLK_F12 + 10,
        Key_F23 = SDLK_F12 + 11,
        Key_F24 = SDLK_F12 + 12,
        Key_F25 = SDLK_F12 + 13,
        Key_F26 = SDLK_F12 + 14,
        Key_F27 = SDLK_F12 + 15,
        Key_F28 = SDLK_F12 + 16,
        Key_F29 = SDLK_F12 + 17,
        Key_F30 = SDLK_F12 + 18,
        Key_F31 = SDLK_F12 + 19,
        Key_F32 = SDLK_F12 + 20,
        Key_F33 = SDLK_F12 + 21,
        Key_F34 = SDLK_F12 + 22,
        Key_F35 = SDLK_F12 + 23,
    };
}

inline GenericValue::GenericValue(const QString& s)
    : type(Type::String), s_val(s.toStdString()), ws_val(s.toStdWString()) {}

using QVariant = GenericValue;
template<typename T>
class QList : public std::vector<T> {
public:
    using std::vector<T>::vector;
    // The inherited constructors exclude the base copy/move constructors, so a
    // plain std::vector<T> needs these to convert into a QList<T>.
    QList(const std::vector<T>& v) : std::vector<T>(v) {}
    QList(std::vector<T>&& v) : std::vector<T>(std::move(v)) {}
    void append(const T& val) { this->push_back(val); }
    void append(T&& val) { this->push_back(std::move(val)); }
    template<typename U>
    QList<T>& operator<<(U&& val) & {
        this->push_back(T(std::forward<U>(val)));
        return *this;
    }
    template<typename U>
    QList<T>&& operator<<(U&& val) && {
        this->push_back(T(std::forward<U>(val)));
        return std::move(*this);
    }
};

using QJsonDocument = JsonDocument;
using QJsonObject = JsonObject;
using QJsonArray = JsonArray;
using QLocalSocket = IpcSocket;
class QJSValue;
class QMenu;

struct QDebugStream {
    template<typename T>
    QDebugStream& operator<<(const T& val) {
        if constexpr (std::is_same_v<std::decay_t<T>, std::wstring>) {
            std::cerr << utf8_encode(val);
        } else if constexpr (std::is_same_v<std::decay_t<T>, const wchar_t*> || std::is_same_v<std::decay_t<T>, wchar_t*>) {
            if (val) std::cerr << utf8_encode(std::wstring(val));
        } else {
            std::cerr << val;
        }
        return *this;
    }
    QDebugStream& operator<<(const QString& s) {
        std::cerr << s.toStdString();
        return *this;
    }
    ~QDebugStream() { std::cerr << std::endl; }
};
inline QDebugStream qDebug() { return QDebugStream(); }

class QObject;

class QTimer {
public:
    struct TimeoutSignal {};
    static inline TimeoutSignal timeout{};
    int interval_ms = 100;
    bool active = false;
    bool single_shot = false;
    uint32_t last_tick = 0;
    SDL_TimerID timer_id = 0;
    std::function<void()> callback;

    static inline std::vector<QTimer*> all_timers;
    static inline std::vector<QTimer*> deferred_deletes;

    QTimer(QObject* parent = nullptr) {
        all_timers.push_back(this);
    }
    ~QTimer() {
        stop();
        auto it = std::find(all_timers.begin(), all_timers.end(), this);
        if (it != all_timers.end()) all_timers.erase(it);
        auto dit = std::find(deferred_deletes.begin(), deferred_deletes.end(), this);
        if (dit != deferred_deletes.end()) deferred_deletes.erase(dit);
    }

    template<typename F>
    static void singleShot(int ms, F&& func) {
        if (ms <= 0) {
            func();
            return;
        }
        auto* t = new QTimer();
        t->single_shot = true;
        t->setInterval(ms);
        t->callback = [f = std::forward<F>(func), t]() mutable {
            f();
            t->deleteLater();
        };
        t->start();
    }

    void setInterval(int ms) { interval_ms = ms; }
    int interval() const { return interval_ms; }
    void start() {
        active = true;
        last_tick = SDL_GetTicks();
    }
    void stop() {
        active = false;
        if (timer_id) {
            SDL_RemoveTimer(timer_id);
            timer_id = 0;
        }
    }
    void deleteLater() {
        stop();
        if (std::find(deferred_deletes.begin(), deferred_deletes.end(), this) == deferred_deletes.end()) {
            deferred_deletes.push_back(this);
        }
    }

    static void process_deferred_deletes() {
        while (!deferred_deletes.empty()) {
            std::vector<QTimer*> batch;
            batch.swap(deferred_deletes);
            for (QTimer* t : batch) {
                delete t;
            }
        }
    }

    void check_tick(uint32_t current_ticks) {
        if (!active || !callback) return;
        if (interval_ms <= 0 || (current_ticks - last_tick >= static_cast<uint32_t>(interval_ms))) {
            last_tick = current_ticks;
            if (single_shot) {
                active = false;
            }
            auto cb = callback;
            cb();
        }
    }

    static void process_all_timers() {
        uint32_t now = SDL_GetTicks();
        auto copy = all_timers;
        for (auto* t : copy) {
            if (std::find(all_timers.begin(), all_timers.end(), t) != all_timers.end()) {
                t->check_tick(now);
            }
        }
    }
};

class QEvent;

class QObject {
public:
    static inline std::vector<QObject*> deferred_deletes;
    virtual ~QObject() {
        auto it = std::find(deferred_deletes.begin(), deferred_deletes.end(), this);
        if (it != deferred_deletes.end()) deferred_deletes.erase(it);
    }
    virtual bool eventFilter(QObject* watched, QEvent* event) { return false; }
    virtual void deleteLater() {
        if (std::find(deferred_deletes.begin(), deferred_deletes.end(), this) == deferred_deletes.end()) {
            deferred_deletes.push_back(this);
        }
    }
    static void process_deferred_deletes() {
        while (!deferred_deletes.empty()) {
            std::vector<QObject*> batch;
            batch.swap(deferred_deletes);
            for (QObject* obj : batch) {
                delete obj;
            }
        }
    }
    template<typename T, typename Func>
    static int connect(T* sender, void*, Func slot) {
        return 1;
    }
    template<typename T, typename R, typename Func>
    static int connect(T* sender, void*, R* receiver, Func slot) {
        return 1;
    }
    template<typename Func>
    static int connect(QTimer* timer, QTimer::TimeoutSignal*, Func&& slot) {
        if (timer) {
            timer->callback = [s = std::forward<Func>(slot)]() mutable { s(); };
        }
        return 1;
    }
    template<typename R, typename Func>
    static int connect(QTimer* timer, QTimer::TimeoutSignal*, R* receiver, Func&& slot) {
        if (timer) {
            if constexpr (std::is_member_function_pointer_v<std::decay_t<Func>>) {
                timer->callback = [receiver, slot]() {
                    if (receiver) (receiver->*slot)();
                };
            } else {
                timer->callback = [s = std::forward<Func>(slot)]() mutable { s(); };
            }
        }
        return 1;
    }
    template<typename Sender, typename Slot>
    static int connect(Sender* sender, std::function<void(const std::string&, IpcSocket*)> Sender::* member, Slot slot) {
        if (sender) {
            sender->*member = [slot](const std::string& msg, IpcSocket* sock) {
                slot(QByteArray(msg), sock);
            };
        }
        return 1;
    }
    template<typename Sender, typename Arg, typename Slot>
    static int connect(Sender* sender, std::function<void(Arg)> Sender::* member, Slot&& slot) {
        if (sender) {
            if constexpr (std::is_invocable_v<Slot, Arg>) {
                sender->*member = std::forward<Slot>(slot);
            } else if constexpr (std::is_invocable_v<Slot>) {
                sender->*member = [s = std::forward<Slot>(slot)](Arg) mutable { s(); };
            }
        }
        return 1;
    }
    // Qt form with an explicit receiver: connect(sender, &Sender::signal, receiver, &Receiver::slot).
    // Each signal arity needs its own overload: a void() signal will not deduce
    // against std::function<void(Arg)>, because function-type deduction matches
    // parameter lists (0 vs 1) rather than deducing Arg = void.
    template<typename Sender, typename R, typename Func>
    static int connect(Sender* sender, std::function<void()> Sender::* member, R* receiver, Func slot) {
        if (sender) {
            sender->*member = [receiver, slot]() { (receiver->*slot)(); };
        }
        return 1;
    }
    template<typename Sender, typename Arg, typename R, typename Func>
    static int connect(Sender* sender, std::function<void(Arg)> Sender::* member, R* receiver, Func slot) {
        if (sender) {
            sender->*member = [receiver, slot](Arg arg) { (receiver->*slot)(arg); };
        }
        return 1;
    }
};
#define Q_ARG(type, data) (data)

namespace QMetaObject {
    using Connection = int;

    inline std::mutex& queue_mutex() {
        static std::mutex m;
        return m;
    }
    inline std::vector<std::function<void()>>& pending_queue() {
        static std::vector<std::function<void()>> q;
        return q;
    }
    inline std::thread::id& main_thread_id() {
        static std::thread::id id = std::this_thread::get_id();
        return id;
    }
    inline void set_main_thread() {
        main_thread_id() = std::this_thread::get_id();
    }
    inline void process_pending_invocations() {
        std::vector<std::function<void()>> batch;
        {
            std::lock_guard<std::mutex> lock(queue_mutex());
            batch.swap(pending_queue());
        }
        for (auto& fn : batch) {
            if (fn) fn();
        }
    }

    template<typename Obj, typename Func>
    inline bool invokeMethod(Obj*, Func&& func) {
        if (std::this_thread::get_id() == main_thread_id()) {
            func();
            return true;
        }
        {
            std::lock_guard<std::mutex> lock(queue_mutex());
            pending_queue().push_back([f = std::forward<Func>(func)]() mutable { f(); });
        }
        SDL_Event ev{};
        ev.type = SDL_USEREVENT;
        SDL_PushEvent(&ev);
        return true;
    }
    template<typename Obj, typename Func, typename ConnType, typename... Rest>
    inline bool invokeMethod(Obj* obj, Func&& func, ConnType, Rest&&...) {
        if constexpr (std::is_invocable_v<Func>) {
            return invokeMethod(obj, std::forward<Func>(func));
        }
        return false;
    }
    template<typename Obj, typename... Args>
    inline bool invokeMethod(Obj*, const char* method_name, Args&&...) {
        if (method_name) {
            std::cerr << "[compat] QMetaObject::invokeMethod by string name not supported: " << method_name << "\n";
        }
        return false;
    }
}

class QThread {
public:
    static void* currentThread() { return nullptr; }
};

class QClipboard {
public:
    QString text() const {
        char* txt = SDL_GetClipboardText();
        QString res(txt ? txt : "");
        if (txt) SDL_free(txt);
        return res;
    }
    void setText(const QString& s) {
        SDL_SetClipboardText(s.toStdString().c_str());
    }
    void setPixmap(const RawPixmap& pm) {
        const std::string tmp_png = "/tmp/sioyek_clipboard_" + std::to_string(getpid()) + ".png";
        if (!save_raw_pixmap_to_png(pm, tmp_png)) return;
        const char* wayland = std::getenv("WAYLAND_DISPLAY");
        std::string cmd = (wayland && wayland[0] != '\0')
            ? ("(wl-copy --type image/png < '" + tmp_png + "') >/dev/null 2>&1 &")
            : ("(xclip -selection clipboard -t image/png -i '" + tmp_png + "') >/dev/null 2>&1 &");
        int rc = std::system(cmd.c_str());
        (void)rc;
    }
};

namespace Qt {
    enum AlignmentFlag {
        AlignLeft = 0x0001,
        AlignRight = 0x0002,
        AlignHCenter = 0x0004,
        AlignJustify = 0x0008,
        AlignTop = 0x0020,
        AlignBottom = 0x0040,
        AlignVCenter = 0x0080,
        AlignCenter = AlignVCenter | AlignHCenter
    };
    enum TextFlag {
        TextWordWrap = 0x1000
    };
    enum SplitBehavior {
        KeepEmptyParts = 0,
        SkipEmptyParts = 1
    };
    enum PenStyle {
        NoPen = 0,
        SolidLine = 1,
        DashLine = 2,
        DotLine = 3
    };
    enum BGMode {
        TransparentMode = 0,
        OpaqueMode = 1
    };
    enum MouseButton {
        NoButton = 0,
        LeftButton = 1,
        RightButton = 2,
        MiddleButton = 4,
        BackButton = 8,
        ForwardButton = 16,
        XButton1 = 8,
        XButton2 = 16
    };
    struct MouseButtons {
        int flags = 0;
        MouseButtons(int f = 0) : flags(f) {}
        bool testFlag(MouseButton b) const { return (flags & b) != 0; }
        operator int() const { return flags; }
    };
    enum ScreenOrientation {
        PrimaryOrientation = 0x00000000,
        PortraitOrientation = 0x00000001,
        LandscapeOrientation = 0x00000002,
        InvertedPortraitOrientation = 0x00000004,
        InvertedLandscapeOrientation = 0x00000008
    };
    enum ConnectionType {
        AutoConnection = 0,
        DirectConnection = 1,
        QueuedConnection = 2,
        BlockingQueuedConnection = 3,
        UniqueConnection = 0x80
    };
    enum ApplicationState { ApplicationActive, ApplicationInactive, ApplicationHidden, ApplicationSuspended };
    enum DateFormat { TextDate, ISODate, RFC2822Date };
    enum CursorShape {
        ArrowCursor = 0,
        UpArrowCursor = 1,
        CrossCursor = 2,
        WaitCursor = 3,
        IBeamCursor = 4,
        SizeVerCursor = 5,
        SizeHorCursor = 6,
        SizeBDiagCursor = 7,
        SizeFDiagCursor = 8,
        SizeAllCursor = 9,
        BlankCursor = 10,
        SplitVCursor = 11,
        SplitHCursor = 12,
        PointingHandCursor = 13,
        ForbiddenCursor = 14,
        WhatsThisCursor = 15,
        BusyCursor = 16
    };
    enum WidgetAttribute {
        WA_DeleteOnClose = 55,
        WA_NoMousePropagation = 73,
        WA_AcceptTouchEvents = 121,
        WA_TransparentForMouseEvents = 122
    };
    enum GestureType {
        TapGesture = 1,
        TapAndHoldGesture = 2,
        PanGesture = 3,
        PinchGesture = 4,
        SwipeGesture = 5
    };
    enum GestureFlag {
        DontStartGestureOnChildren = 0x01,
        ReceivePartialGestures = 0x02,
        IgnoredGesturesPropagateToParent = 0x04
    };
    enum GestureState {
        NoGesture = 0,
        GestureStarted = 1,
        GestureUpdated = 2,
        GestureFinished = 3,
        GestureCanceled = 4
    };
    enum class ColorScheme { Unknown, Light, Dark };
    enum WindowState {
        WindowNoState = 0,
        WindowMinimized = 1,
        WindowMaximized = 2,
        WindowFullScreen = 4,
        WindowActive = 8
    };
    enum WindowType {
        Widget = 0,
        Window = 1,
        WindowTitleHint = 2,
        WindowSystemMenuHint = 4,
        WindowMinMaxButtonsHint = 8,
        WindowCloseButtonHint = 16,
        WindowContextHelpButtonHint = 32,
        CustomizeWindowHint = 64
    };
    struct WindowFlags {
        int flags = 0;
        WindowFlags(int f = 0) : flags(f) {}
        bool testFlag(WindowType t) const { return (flags & t) != 0; }
        WindowFlags& operator|=(int f) { flags |= f; return *this; }
        WindowFlags& operator&=(int f) { flags &= f; return *this; }
        WindowFlags operator|(int f) const { return WindowFlags(flags | f); }
        WindowFlags operator&(int f) const { return WindowFlags(flags & f); }
        WindowFlags operator~() const { return WindowFlags(~flags); }
        operator int() const { return flags; }
    };
}

class QStyleHints {
public:
    Qt::ColorScheme colorScheme() const { return Qt::ColorScheme::Light; }
};

inline void initializeOpenGLFunctions() {}

struct QFont;

class QDesktopWidget {
public:
    float devicePixelRatioF() const { return 1.0f; }
};

class QScreen {
public:
    Qt::ScreenOrientation orientation() const { return Qt::LandscapeOrientation; }
    QRect geometry() const { return QRect(0, 0, 1920, 1080); }
};

class QGuiApplication {
public:
    static inline void* applicationStateChanged = nullptr;
    static QGuiApplication* instance() { static QGuiApplication app; return &app; }
    static Qt::ApplicationState applicationState() { return Qt::ApplicationActive; }
    static QStyleHints* styleHints() { static QStyleHints sh; return &sh; }
    static void quit() {
        SDL_Event ev;
        ev.type = SDL_QUIT;
        SDL_PushEvent(&ev);
    }
    void* thread() const { return nullptr; }

    static QClipboard* clipboard() {
        static QClipboard clip;
        return &clip;
    }
    struct PrimaryScreen : public QScreen {
        float devicePixelRatio() const { return 1.0f; }
    };
    static PrimaryScreen* primaryScreen() {
        static PrimaryScreen s;
        return &s;
    }
    static std::vector<QScreen*> screens() {
        static std::vector<QScreen*> s = { primaryScreen() };
        return s;
    }
    static Qt::MouseButtons mouseButtons() {
        Uint32 b = SDL_GetMouseState(nullptr, nullptr);
        int res = 0;
        if (b & SDL_BUTTON(SDL_BUTTON_LEFT)) res |= Qt::MouseButton::LeftButton;
        if (b & SDL_BUTTON(SDL_BUTTON_RIGHT)) res |= Qt::MouseButton::RightButton;
        if (b & SDL_BUTTON(SDL_BUTTON_MIDDLE)) res |= Qt::MouseButton::MiddleButton;
        if (b & SDL_BUTTON(SDL_BUTTON_X1)) res |= Qt::MouseButton::XButton1;
        if (b & SDL_BUTTON(SDL_BUTTON_X2)) res |= Qt::MouseButton::XButton2;
        return Qt::MouseButtons(res);
    }
    static QModifierFlags keyboardModifiers() { return queryKeyboardModifiers(); }
    static void postEvent(QObject*, void*) {}
    static void sendEvent(QObject*, void*) {}
    static void processEvents() {
        QTimer::process_all_timers();
    }
    static void setCursorFlashTime(int) {}
    static void setAttribute(int, bool = true) {}
    static void setApplicationName(const QString&) {}
    static void setApplicationVersion(const QString&) {}
    void setDesktopFileName(const QString&) {}
    void setStyle(const QString&) {}
    static QString applicationDirPath() {
        char buf[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (len > 0) {
            buf[len] = '\0';
            return QString::fromStdString(std::filesystem::path(buf).parent_path().string());
        }
        return QString(".");
    }
    static QString applicationFilePath() {
        char buf[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (len > 0) {
            buf[len] = '\0';
            return QString::fromStdString(buf);
        }
        return QString("sioyek");
    }
    static QDesktopWidget* desktop() {
        static QDesktopWidget d;
        return &d;
    }
    static QModifierFlags queryKeyboardModifiers() {
        SDL_Keymod mod = SDL_GetModState();
        int res = 0;
        if (mod & KMOD_SHIFT) res |= static_cast<int>(Qt::ShiftModifier);
        if (mod & KMOD_CTRL)  res |= static_cast<int>(Qt::ControlModifier);
        if (mod & KMOD_ALT)   res |= static_cast<int>(Qt::AltModifier);
        if (mod & KMOD_GUI)   res |= static_cast<int>(Qt::MetaModifier);
        return QModifierFlags(res);
    }
    static QFont font();
};
using QApplication = QGuiApplication;
using QCoreApplication = QGuiApplication;

class QWidget;
using QMainWindow = QWidget;

inline QByteArray qgetenv(const char* varName) {
    const char* val = getenv(varName);
    return QByteArray(val ? val : "");
}

class QFile;
class QDir;
class QFileInfo {
    std::filesystem::path p;
public:
    QFileInfo(const QString& path) : p(path.toStdWString()) {}
    QFileInfo(const std::wstring& path) : p(path) {}
    QFileInfo(const QFile& file);
    bool isRelative() const { return p.is_relative(); }
    bool isDir() const { return std::filesystem::is_directory(p); }
    bool isFile() const { return std::filesystem::is_regular_file(p); }
    QString filePath() const { return QString::fromStdWString(p.wstring()); }
    QString absoluteFilePath() const { return QString::fromStdWString(std::filesystem::absolute(p).wstring()); }
    QString absolutePath() const { return QString::fromStdWString(p.parent_path().wstring()); }
    QString fileName() const { return QString::fromStdWString(p.filename().wstring()); }
    QDir dir() const;
};

class QDir {
    std::filesystem::path p;
public:
    enum Filter { Files = 1, Dirs = 2, NoSymLinks = 4, NoDot = 8, NoDotDot = 16, Readable = 32, AllEntries = 63 };
    enum SortFlag { Time = 1, Name = 2 };
    static QChar separator() { return QChar('/'); }
    static QString homePath() {
        const char* home = std::getenv("HOME");
        return QString::fromStdWString(std::filesystem::path(home ? home : ".").wstring());
    }
    int filter_flags = AllEntries;
    int sort_flags = Name;
    QDir() = default;
    QDir(const std::filesystem::path& path) : p(path) {}
    QDir(const QString& path) : p(path.toStdWString()) {}
    QDir(const char* path) : p(path ? path : "") {}
    void setFilter(int f) { filter_flags = f; }
    void setSorting(int s) { sort_flags = s; }
    static bool match_wildcard(const std::string& pattern, const std::string& str) {
        size_t pi = 0, si = 0, star = std::string::npos, match_s = 0;
        while (si < str.size()) {
            if (pi < pattern.size() && (pattern[pi] == '?' || std::tolower((unsigned char)pattern[pi]) == std::tolower((unsigned char)str[si]))) {
                ++pi; ++si;
            } else if (pi < pattern.size() && pattern[pi] == '*') {
                star = pi++; match_s = si;
            } else if (star != std::string::npos) {
                pi = star + 1; si = ++match_s;
            } else {
                return false;
            }
        }
        while (pi < pattern.size() && pattern[pi] == '*') ++pi;
        return pi == pattern.size();
    }
    std::vector<QFileInfo> entryInfoList(const QStringList& nameFilters = {}, int extraFilter = 0) const {
        std::vector<QFileInfo> res;
        std::error_code ec;
        if (!std::filesystem::exists(p, ec) || !std::filesystem::is_directory(p, ec)) return res;
        int eff = extraFilter ? extraFilter : filter_flags;
        std::vector<std::filesystem::directory_entry> entries;
        for (const auto& entry : std::filesystem::directory_iterator(p, std::filesystem::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            bool is_dir = entry.is_directory(ec);
            bool is_file = entry.is_regular_file(ec);
            if ((eff & Files) && !(eff & Dirs) && !is_file) continue;
            if ((eff & Dirs) && !(eff & Files) && !is_dir) continue;
            if (!nameFilters.empty()) {
                std::string fname = entry.path().filename().string();
                bool ok = false;
                for (const auto& f : nameFilters) {
                    if (match_wildcard(f.toStdString(), fname)) { ok = true; break; }
                }
                if (!ok) continue;
            }
            entries.push_back(entry);
        }
        if (sort_flags & Time) {
            std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
                std::error_code e1, e2;
                return a.last_write_time(e1) > b.last_write_time(e2);
            });
        } else {
            std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
                return a.path().filename().string() < b.path().filename().string();
            });
        }
        for (const auto& e : entries) {
            res.emplace_back(e.path().wstring());
        }
        return res;
    }
    bool mkpath(const QString& dirPath) const {
        std::error_code ec;
        std::filesystem::path target(dirPath.toStdWString());
        if (target.is_relative() && !p.empty()) target = p / target;
        std::filesystem::create_directories(target, ec);
        return !ec;
    }
    QString canonicalPath() const {
        try { return QString::fromStdWString(std::filesystem::canonical(p).wstring()); }
        catch (...) { return QString::fromStdWString(p.wstring()); }
    }
    QString absoluteFilePath(const QString& file) const {
        return QString::fromStdWString((p / std::filesystem::path(file.toStdWString())).wstring());
    }
    QString filePath(const QString& file) const {
        return absoluteFilePath(file);
    }
};

using QFileInfoList = std::vector<QFileInfo>;

class QTextDocumentFragment {
public:
    static QTextDocumentFragment fromHtml(const QString&) { return QTextDocumentFragment(); }
    QString toPlainText() const { return QString(); }
};

inline QDir QFileInfo::dir() const {
    return QDir(p.parent_path());
}

namespace QIODevice {
    enum OpenModeFlag {
        ReadOnly = 1,
        WriteOnly = 2,
        ReadWrite = 3,
        Text = 4
    };
}
namespace QIODeviceBase = QIODevice;

class QFile {
    std::filesystem::path p;
    std::string content;
    std::ofstream out_stream;
public:
    enum OpenModeFlag {
        ReadOnly = 1,
        WriteOnly = 2,
        ReadWrite = 3,
        Text = 4,
        Append = 8
    };

    static std::filesystem::path resolve_qt_resource(const std::filesystem::path& raw) {
        std::string s = raw.string();
        if (s.rfind(":/", 0) != 0) return raw;
        std::string rel = s.substr(2);
        std::vector<std::filesystem::path> candidates = {
            std::filesystem::path(rel),
            std::filesystem::path("/usr/share/sioyek") / rel
        };
        char buf[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (len > 0) {
            buf[len] = '\0';
            std::filesystem::path exe_dir = std::filesystem::path(buf).parent_path();
            candidates.push_back(exe_dir / rel);
            candidates.push_back(exe_dir.parent_path() / rel);
            candidates.push_back(exe_dir.parent_path() / "share/sioyek" / rel);
        }
        std::error_code ec;
        for (const auto& c : candidates) {
            if (std::filesystem::exists(c, ec)) return c;
        }
        return std::filesystem::path(rel);
    }

    QFile(const QString& path) : p(resolve_qt_resource(std::filesystem::path(path.toStdWString()))) {}
    QString fileName() const { return QString::fromStdWString(p.filename().wstring()); }
    QString filePath() const { return QString::fromStdWString(p.wstring()); }
    bool exists() const { return std::filesystem::exists(p); }
    static bool exists(const QString& path) { return std::filesystem::exists(resolve_qt_resource(std::filesystem::path(path.toStdWString()))); }
    bool rename(const QString& new_name) {
        std::error_code ec;
        std::filesystem::rename(p, new_name.toStdWString(), ec);
        if (!ec) { p = new_name.toStdWString(); return true; }
        return false;
    }
    bool rename(const QString& old_name, const QString& new_name) {
        std::error_code ec;
        std::filesystem::rename(old_name.toStdWString(), new_name.toStdWString(), ec);
        return !ec;
    }
    bool open(int mode = ReadOnly) {
        bool ok = true;
        if (mode & ReadOnly) {
            std::ifstream f(p, std::ios::binary);
            if (!f.is_open()) {
                if (!(mode & WriteOnly)) return false;
            } else {
                content.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            }
        }
        if (mode & WriteOnly) {
            if (out_stream.is_open()) out_stream.close();
            std::ios::openmode om = std::ios::binary | ((mode & Append) ? std::ios::app : std::ios::trunc);
            out_stream.open(p, om);
            ok = out_stream.is_open();
        }
        return ok;
    }
    void close() {
        if (out_stream.is_open()) {
            out_stream.flush();
            out_stream.close();
        }
    }
    void write(const char* s) {
        if (s) write(std::string(s));
    }
    void write(const QString& s) {
        write(s.toStdString());
    }
    void write(const std::string& s) {
        if (!out_stream.is_open()) out_stream.open(p, std::ios::binary | std::ios::trunc);
        if (out_stream.is_open()) {
            out_stream.write(s.data(), static_cast<std::streamsize>(s.size()));
            out_stream.flush();
        }
    }
    void write(const QByteArray& b) {
        write(b.toStdString());
    }
    std::string readAll() const { return content; }
};

inline QFileInfo::QFileInfo(const QFile& file) : p(file.filePath().toStdWString()) {}

class QStandardPaths {
public:
    enum StandardLocation { AppDataLocation, AppConfigLocation, CacheLocation, DocumentsLocation };
    static QStringList standardLocations(StandardLocation loc) {
        QStringList res;
        const char* home = getenv("HOME");
        std::string home_str = home ? home : "/tmp";
        const char* xdg_data = getenv("XDG_DATA_HOME");
        const char* xdg_config = getenv("XDG_CONFIG_HOME");

        if (loc == AppDataLocation) {
            if (xdg_data && strlen(xdg_data) > 0) {
                res.push_back(QString::fromStdString(std::string(xdg_data) + "/sioyek"));
            } else {
                res.push_back(QString::fromStdString(home_str + "/.local/share/sioyek"));
            }
        } else if (loc == AppConfigLocation) {
            if (xdg_config && strlen(xdg_config) > 0) {
                res.push_back(QString::fromStdString(std::string(xdg_config) + "/sioyek"));
            } else {
                res.push_back(QString::fromStdString(home_str + "/.config/sioyek"));
            }
            res.push_back(QString("/etc/sioyek"));
        } else {
            res.push_back(QString::fromStdString(home_str));
        }
        return res;
    }
};

class QFileSystemWatcher : public QObject {
public:
    std::function<void(const QString&)> fileChanged;
    std::function<void(const QString&)> directoryChanged;
    int inotify_fd = -1;
    std::map<int, std::string> wd_to_path;
    static inline std::vector<QFileSystemWatcher*> all_watchers;

    QFileSystemWatcher() {
        inotify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        all_watchers.push_back(this);
    }
    ~QFileSystemWatcher() override {
        auto it = std::find(all_watchers.begin(), all_watchers.end(), this);
        if (it != all_watchers.end()) all_watchers.erase(it);
        if (inotify_fd >= 0) {
            ::close(inotify_fd);
            inotify_fd = -1;
        }
    }
    void addPath(const QString& path) {
        if (inotify_fd < 0 || path.isEmpty()) return;
        std::string p = path.toStdString();
        int wd = inotify_add_watch(inotify_fd, p.c_str(), IN_MODIFY | IN_CLOSE_WRITE | IN_MOVE_SELF | IN_DELETE_SELF | IN_ATTRIB);
        if (wd >= 0) {
            wd_to_path[wd] = p;
        }
    }
    void addPaths(const QStringList& paths) {
        for (const auto& p : paths) addPath(p);
    }
    void removePath(const QString& path) {
        if (inotify_fd < 0) return;
        std::string p = path.toStdString();
        for (auto it = wd_to_path.begin(); it != wd_to_path.end(); ) {
            if (it->second == p) {
                inotify_rm_watch(inotify_fd, it->first);
                it = wd_to_path.erase(it);
            } else {
                ++it;
            }
        }
    }
    void poll_events() {
        if (inotify_fd < 0) return;
        alignas(struct inotify_event) char buf[4096];
        while (true) {
            ssize_t len = ::read(inotify_fd, buf, sizeof(buf));
            if (len <= 0) break;
            ssize_t offset = 0;
            while (offset < len) {
                const auto* ev = reinterpret_cast<const struct inotify_event*>(buf + offset);
                auto it = wd_to_path.find(ev->wd);
                if (it != wd_to_path.end()) {
                    std::string p = it->second;
                    bool is_dir = std::filesystem::is_directory(p);
                    if (ev->mask & (IN_IGNORED | IN_DELETE_SELF | IN_MOVE_SELF)) {
                        wd_to_path.erase(it);
                        if (std::filesystem::exists(p)) {
                            addPath(QString::fromStdString(p));
                        }
                    }
                    QString qp = QString::fromStdString(p);
                    if (is_dir) {
                        if (directoryChanged) directoryChanged(qp);
                    } else {
                        if (fileChanged) fileChanged(qp);
                    }
                }
                offset += static_cast<ssize_t>(sizeof(struct inotify_event) + ev->len);
            }
        }
    }
    static void poll_all() {
        auto copy = all_watchers;
        for (auto* w : copy) {
            if (std::find(all_watchers.begin(), all_watchers.end(), w) != all_watchers.end()) {
                w->poll_events();
            }
        }
    }
};

class QTextStream {
    QFile* file = nullptr;
public:
    QTextStream(QFile* f) : file(f) {}
    QString readAll() {
        if (file) return QString(file->readAll());
        return QString();
    }
};

using QPixmap = RawPixmap;

namespace std {
    template<>
    struct hash<QString> {
        size_t operator()(const QString& s) const noexcept {
            return std::hash<std::wstring>{}(s.toStdWString());
        }
    };
}

class QUrlQuery {
public:
    std::map<std::string, std::string> items;
    QUrlQuery(const QString& fragment = QString()) {
        std::string str = fragment.toStdString();
        size_t start = 0;
        while (start < str.size()) {
            size_t amp = str.find('&', start);
            if (amp == std::string::npos) amp = str.size();
            size_t eq = str.find('=', start);
            if (eq != std::string::npos && eq < amp) {
                items[str.substr(start, eq - start)] = str.substr(eq + 1, amp - eq - 1);
            }
            start = amp + 1;
        }
    }
    QString queryItemValue(const QString& key, int = 0) const {
        auto it = items.find(key.toStdString());
        if (it != items.end()) return QString::fromStdString(it->second);
        return QString();
    }
};

class QUrl {
public:
    enum ParsingMode { TolerantMode, StrictMode };
    enum UserInputResolutionOption { DefaultResolution = 0, AssumeLocalFile = 1 };
    enum ComponentFormattingOption { FullyDecoded = 0 };

    std::string s;
    QUrl() = default;
    QUrl(const QString& url) : s(url.toStdString()) {}
    QUrl(const std::string& url) : s(url) {}

    static QUrl fromUserInput(const QString& userInput, const QString& = "", int = 0) {
        return QUrl(userInput);
    }
    bool isLocalFile() const {
        return s.rfind("file:", 0) == 0 || s.rfind("/", 0) == 0;
    }
    QString fragment() const {
        size_t hash = s.find('#');
        if (hash != std::string::npos) return QString::fromStdString(s.substr(hash + 1));
        return QString();
    }
    QString path() const {
        std::string p = s;
        size_t hash = p.find('#');
        if (hash != std::string::npos) p = p.substr(0, hash);
        if (p.rfind("file://", 0) == 0) p = p.substr(7);
        else if (p.rfind("file:", 0) == 0) p = p.substr(5);
        return QString::fromStdString(p);
    }
    QString toString() const { return QString(s); }
    QString host() const { return QString(); }
    QString toLocalFile() const { return path(); }
    QString fileName() const {
        std::filesystem::path p(s);
        return QString::fromStdWString(p.filename().wstring());
    }
    static QByteArray toPercentEncoding(const QString& str) { return QByteArray(str.toStdString()); }
};

class QSurfaceFormat {
public:
    enum OpenGLContextProfile { NoProfile, CoreProfile, CompatibilityProfile };
    void setVersion(int, int) {}
    void setProfile(OpenGLContextProfile) {}
    void setSamples(int) {}
    static void setDefaultFormat(const QSurfaceFormat&) {}
};

class QSGRendererInterface {
public:
    enum GraphicsApi { OpenGL };
};

class QQuickWindow {
public:
    static void setGraphicsApi(int) {}
    static void setGraphicsApi(QSGRendererInterface::GraphicsApi) {}
};

class QFontDatabase {
public:
    static int addApplicationFont(const QString&) { return 0; }
    static QStringList applicationFontFamilies(int) {
        return QStringList{ QString("JetBrains Mono") };
    }
};

template<typename T>
inline int qmlRegisterType(const char*, int, int, const char*) { return 0; }

class QCommandLineOption {
public:
    QString name;
    std::vector<std::string> all_names;
    QString desc;
    QString valName;
    QString defVal;
    QCommandLineOption(const QString& n, const QString& d = "", const QString& v = "", const QString& def = "")
        : name(n), desc(d), valName(v), defVal(def) {
        if (!n.isEmpty()) all_names.push_back(n.toStdString());
    }
    QCommandLineOption(const QStringList& names, const QString& d = "", const QString& v = "", const QString& def = "")
        : desc(d), valName(v), defVal(def) {
        if (!names.empty()) name = names[0];
        for (const auto& nm : names) {
            all_names.push_back(nm.toStdString());
        }
    }
    bool takes_value() const { return !valName.isEmpty(); }
    void setDescription(const QString& d) { desc = d; }
    void setDefaultValue(const QString& v) { defVal = v; }
};

class QCommandLineParser {
public:
    std::vector<QCommandLineOption> options;
    std::map<std::string, std::vector<std::string>> parsed_options;
    std::vector<std::string> pos_args;
    std::string app_desc;
    std::string err_text;
    bool has_help_opt = false;
    bool has_version_opt = false;

    void setApplicationDescription(const QString& d) { app_desc = d.toStdString(); }
    void addHelpOption() { has_help_opt = true; }
    void addVersionOption() { has_version_opt = true; }
    void addOption(const QCommandLineOption& opt) { options.push_back(opt); }
    void addPositionalArgument(const QString&, const QString&, const QString& = "") {}

    const QCommandLineOption* find_option(const std::string& opt_name) const {
        for (const auto& opt : options) {
            for (const auto& nm : opt.all_names) {
                if (nm == opt_name) return &opt;
            }
        }
        return nullptr;
    }

    QString helpText() const {
        std::ostringstream oss;
        if (!app_desc.empty()) oss << app_desc << "\n\n";
        oss << "Options:\n";
        if (has_help_opt) oss << "  -h, --help\tDisplay help on commandline options.\n";
        if (has_version_opt) oss << "  -v, --version\tDisplay version information.\n";
        for (const auto& opt : options) {
            oss << "  --" << opt.name.toStdString();
            if (opt.takes_value()) oss << " <" << opt.valName.toStdString() << ">";
            if (!opt.desc.isEmpty()) oss << "\t" << opt.desc.toStdString();
            oss << "\n";
        }
        return QString::fromStdString(oss.str());
    }

    bool parse(const QStringList& args) {
        parsed_options.clear();
        pos_args.clear();
        bool positional_only = false;
        for (size_t i = 1; i < args.size(); ++i) {
            std::string arg = args[i].toStdString();
            if (positional_only) {
                pos_args.push_back(arg);
                continue;
            }
            if (arg == "--") {
                positional_only = true;
                continue;
            }
            if (arg.rfind("--", 0) == 0 && arg.size() > 2) {
                size_t eq = arg.find('=');
                if (eq != std::string::npos) {
                    std::string opt_name = arg.substr(2, eq - 2);
                    std::string val = arg.substr(eq + 1);
                    const QCommandLineOption* def = find_option(opt_name);
                    std::string key = def ? def->name.toStdString() : opt_name;
                    parsed_options[key].push_back(val);
                } else {
                    std::string opt_name = arg.substr(2);
                    const QCommandLineOption* def = find_option(opt_name);
                    std::string key = def ? def->name.toStdString() : opt_name;
                    if (def && def->takes_value() && i + 1 < args.size()) {
                        parsed_options[key].push_back(args[++i].toStdString());
                    } else {
                        parsed_options[key].push_back("");
                    }
                }
            } else if (arg.rfind("-", 0) == 0 && arg.size() > 1) {
                std::string opt_name = arg.substr(1);
                const QCommandLineOption* def = find_option(opt_name);
                std::string key = def ? def->name.toStdString() : opt_name;
                if (def && def->takes_value() && i + 1 < args.size()) {
                    parsed_options[key].push_back(args[++i].toStdString());
                } else {
                    parsed_options[key].push_back("");
                }
            } else {
                pos_args.push_back(arg);
            }
        }
        return true;
    }

    void process(const QStringList& args) {
        parse(args);
        if (has_help_opt && (isSet("help") || isSet("h"))) {
            std::cout << helpText().toStdString();
            std::exit(0);
        }
    }
    bool isSet(const QString& name) const {
        return parsed_options.find(name.toStdString()) != parsed_options.end();
    }
    QString value(const QString& name) const {
        auto it = parsed_options.find(name.toStdString());
        if (it != parsed_options.end() && !it->second.empty()) {
            return QString::fromStdString(it->second.back());
        }
        return QString();
    }
    QStringList values(const QString& name) const {
        QStringList res;
        auto it = parsed_options.find(name.toStdString());
        if (it != parsed_options.end()) {
            for (const auto& s : it->second) res.push_back(QString::fromStdString(s));
        }
        return res;
    }
    QStringList positionalArguments() const {
        QStringList res;
        for (const auto& s : pos_args) res.push_back(QString::fromStdString(s));
        return res;
    }
    QString errorText() const { return QString::fromStdString(err_text); }
};

inline QCommandLineParser* get_command_line_parser() {
    QCommandLineParser* parser = new QCommandLineParser();
    parser->setApplicationDescription("Sioyek is a PDF reader designed for reading research papers and technical books.");

    parser->addOption(QCommandLineOption("new-window", "Open the file in a new window but within the same sioyek instance."));
    parser->addOption(QCommandLineOption("reuse-window", "Force sioyek to reuse the current window."));
    parser->addOption(QCommandLineOption("nofocus", "Do not bring the sioyek instance to foreground."));
    parser->addOption(QCommandLineOption("version", "Print sioyek version."));
    parser->addOption(QCommandLineOption("page", "Which page to open.", "page"));
    parser->addOption(QCommandLineOption("focus-text", "Set a visual mark on line including <text>.", "focus-text"));
    parser->addOption(QCommandLineOption("focus-text-page", "Specifies the page which is used for focus-text", "focus-text-page"));
    parser->addOption(QCommandLineOption("inverse-search", "The command to execute when performing inverse search.", "command"));
    parser->addOption(QCommandLineOption("execute-command", "The command to execute on running instance of sioyek", "execute-command"));
    parser->addOption(QCommandLineOption("execute-command-data", "Optional data for execute-command command", "execute-command-data"));
    parser->addOption(QCommandLineOption("forward-search-file", "Perform forward search on file <file>.", "file"));
    parser->addOption(QCommandLineOption("forward-search-line", "Perform forward search on line <line>.", "line"));
    parser->addOption(QCommandLineOption("forward-search-column", "Perform forward search on column <column>.", "column"));
    parser->addOption(QCommandLineOption("zoom", "Set zoom level to <zoom>.", "zoom"));
    parser->addOption(QCommandLineOption("xloc", "Set x position within page to <xloc>.", "xloc"));
    parser->addOption(QCommandLineOption("yloc", "Set y position within page to <yloc>.", "yloc"));
    parser->addOption(QCommandLineOption("window-id", "Apply command to window with id <window-id>", "window-id"));
    parser->addOption(QCommandLineOption("shared-database-path", "Specify which file to use for shared data.", "path"));
    parser->addOption(QCommandLineOption("verbose", "Print extra information in command line."));
    parser->addOption(QCommandLineOption("wait-for-response", "Wait for the command to finish before returning."));
    parser->addOption(QCommandLineOption("no-auto-config", "Disables all config files except the ones next to the executable."));

    parser->addHelpOption();
    return parser;
}

struct QNetworkAccessManager;
struct QNetworkReply;
struct QNetworkRequest;
void sioyek_http_start_async(QNetworkAccessManager* mgr, QNetworkReply* reply,
                             const std::string& method, const QNetworkRequest& req,
                             const std::string& body);

struct QNetworkReply : public QObject {
    std::function<void()> readyRead;
    std::function<void()> finished;
    QUrl req_url;
    QByteArray response_data;
    std::string content_type_hdr;
    long http_status = 0;
    bool running = true;
    std::map<std::string, GenericValue> props;

    QByteArray readAll() { return response_data; }
    void setProperty(const char* k, const char* v) { if (k) props[k] = GenericValue(v ? std::string(v) : std::string()); }
    void setProperty(const char* k, const GenericValue& v) { if (k) props[k] = v; }
    void setProperty(const char* k, const QString& v) { if (k) props[k] = GenericValue(v); }
    bool isRunning() const { return running; }
    GenericValue property(const char* k) const {
        if (!k) return GenericValue();
        auto it = props.find(k);
        return (it != props.end()) ? it->second : GenericValue();
    }
    QUrl url() const { return req_url; }
    GenericValue header(int h) const {
        if (h == 1 && !content_type_hdr.empty()) {
            return GenericValue(content_type_hdr);
        }
        return GenericValue();
    }
};

struct QNetworkRequest {
    enum KnownHeaders { ContentTypeHeader = 1, ContentLengthHeader = 2 };
    QUrl req_url;
    std::vector<std::pair<std::string, std::string>> raw_headers;
    void setRawHeader(const std::string& k, const std::string& v) { raw_headers.emplace_back(k, v); }
    void setRawHeader(const char* k, const char* v) { if (k && v) raw_headers.emplace_back(k, v); }
    void setRawHeader(const QByteArray& k, const QByteArray& v) { raw_headers.emplace_back(k.toStdString(), v.toStdString()); }
    void setUrl(const QUrl& u) { req_url = u; }
};

struct QNetworkAccessManager {
    struct CompletedItem {
        QNetworkAccessManager* mgr = nullptr;
        QNetworkReply* reply = nullptr;
        std::string body;
        std::string content_type;
        long http_code = 0;
    };

    std::function<void(QNetworkReply*)> finished;
    std::vector<QNetworkReply*> active_replies;

    static inline std::mutex& completed_mutex() {
        static std::mutex m;
        return m;
    }
    static inline std::vector<CompletedItem>& completed_queue() {
        static std::vector<CompletedItem> q;
        return q;
    }
    static void enqueue_completed(QNetworkAccessManager* mgr, QNetworkReply* reply,
                                  std::string body, std::string content_type, long http_code) {
        {
            std::lock_guard<std::mutex> lock(completed_mutex());
            completed_queue().push_back({ mgr, reply, std::move(body), std::move(content_type), http_code });
        }
        SDL_Event ev{};
        ev.type = SDL_USEREVENT;
        SDL_PushEvent(&ev);
    }
    static void poll_all() {
        std::vector<CompletedItem> batch;
        {
            std::lock_guard<std::mutex> lock(completed_mutex());
            batch.swap(completed_queue());
        }
        for (auto& item : batch) {
            if (!item.reply) continue;
            item.reply->response_data = QByteArray(item.body);
            item.reply->content_type_hdr = item.content_type;
            item.reply->http_status = item.http_code;
            item.reply->running = false;
            if (item.mgr) {
                auto& act = item.mgr->active_replies;
                act.erase(std::remove(act.begin(), act.end(), item.reply), act.end());
            }
            if (item.reply->readyRead) item.reply->readyRead();
            if (item.reply->finished) item.reply->finished();
            if (item.mgr && item.mgr->finished) item.mgr->finished(item.reply);
        }
    }

    template<typename T>
    std::vector<T> findChildren() const {
        if constexpr (std::is_same_v<T, QNetworkReply*>) {
            return active_replies;
        }
        return {};
    }
    QNetworkReply* start_request(const std::string& method, const QNetworkRequest& req, const std::string& body) {
        auto* reply = new QNetworkReply();
        reply->req_url = req.req_url;
        reply->running = true;
        active_replies.push_back(reply);
        sioyek_http_start_async(this, reply, method, req, body);
        return reply;
    }
    QNetworkReply* head(const QNetworkRequest& req) { return start_request("HEAD", req, ""); }
    QNetworkReply* get(const QNetworkRequest& req, const std::string& body = "") { return start_request("GET", req, body); }
    QNetworkReply* get(const QNetworkRequest& req, const QString& body) { return start_request("GET", req, body.toStdString()); }
    QNetworkReply* post(const QNetworkRequest& req, const std::string& body = "") { return start_request("POST", req, body); }
    QNetworkReply* post(const QNetworkRequest& req, const QString& body) { return start_request("POST", req, body.toStdString()); }
    QNetworkReply* post(const QNetworkRequest& req, const QByteArray& body) { return start_request("POST", req, body.toStdString()); }
};

class QMouseEvent {
public:
    int x_pos = 0, y_pos = 0;
    int btn = 0;
    int held_buttons = 0;
    QModifierFlags mods;
    QMouseEvent(int x = 0, int y = 0, int b = 0, int btns = 0, QModifierFlags m = QModifierFlags())
        : x_pos(x), y_pos(y), btn(b), held_buttons(btns), mods(m) {}
    int x() const { return x_pos; }
    int y() const { return y_pos; }
    int button() const { return btn; }
    Qt::MouseButtons buttons() const { return Qt::MouseButtons(held_buttons); }
    QModifierFlags modifiers() const { return mods; }
    QPoint pos() const { return QPoint(x_pos, y_pos); }
    QPoint globalPos() const { return pos(); }
};

struct QPointingDevice {
    enum class PointerType { Unknown, Generic, Finger, Pen, Eraser, Cursor };
    PointerType pointerType() const { return PointerType::Generic; }
};

class QWheelEvent {
public:
    int delta_val = 0;
    int x_pos = 0, y_pos = 0;
    int x_delta = 0, y_delta = 0;
    QModifierFlags mods;
    QWheelEvent(int d = 0, int x = 0, int y = 0, QModifierFlags m = QModifierFlags())
        : delta_val(d), x_pos(x), y_pos(y), x_delta(0), y_delta(d), mods(m) {}
    QWheelEvent(int dx, int dy, int x, int y, QModifierFlags m = QModifierFlags())
        : delta_val(dy), x_pos(x), y_pos(y), x_delta(dx), y_delta(dy), mods(m) {}
    int delta() const { return delta_val; }
    QPoint pos() const { return QPoint(x_pos, y_pos); }
    QPoint position() const { return QPoint(x_pos, y_pos); }
    QPoint angleDelta() const { return QPoint(x_delta, delta_val); }
    QModifierFlags modifiers() const { return mods; }
    QPointingDevice* pointingDevice() const { static QPointingDevice dev; return &dev; }
};

class QFocusEvent {};
class QResizeEvent {
public:
    int w = 0, h = 0;
    QResizeEvent(int width = 0, int height = 0) : w(width), h(height) {}
    QResizeEvent(const QSize& s, const QSize& = {}) : w(s.width()), h(s.height()) {}
    QSize size() const { return QSize(w, h); }
    QResizeEvent* clone() const { return new QResizeEvent(*this); }
};
class QCloseEvent {};

class QMimeData {
public:
    bool hasUrls() const { return false; }
    std::vector<QUrl> urls() const { return {}; }
};
class QDragEnterEvent {
public:
    void acceptProposedAction() {}
};
class QDragMoveEvent {
public:
    void acceptProposedAction() {}
};
class QDropEvent {
public:
    QMimeData* mimeData() const { static QMimeData m; return &m; }
};
class QPaintEvent {};
class QLayout;

class QGesture {
public:
    virtual ~QGesture() = default;
    int state() const { return 0; }
};
class QTapAndHoldGesture : public QGesture {
public:
    QPointF position() const { return QPointF(); }
};
class QPinchGesture : public QGesture {
public:
    float scaleFactor() const { return 1.0f; }
    float lastScaleFactor() const { return 1.0f; }
    QPointF centerPoint() const { return QPointF(); }
};
class QGestureEvent : public QEvent {
public:
    QGesture* gesture(int) const { return nullptr; }
};

using qint64 = int64_t;

class QWidget : public QObject {
public:
    int widget_width = 1024;
    int widget_height = 768;
    QWidget* parent_w = nullptr;
    bool visible = true;
    bool focused = true;
    bool needs_repaint = false;
    QWidget(QWidget* parent = nullptr) : parent_w(parent) {}
    virtual ~QWidget() = default;
    virtual void setFocus() { focused = true; }
    virtual void show() { visible = true; needs_repaint = true; }
    virtual void hide() { visible = false; needs_repaint = true; }
    virtual void setVisible(bool v) { visible = v; needs_repaint = true; }
    virtual bool isVisible() const { return visible; }
    virtual void raise() {}
    virtual void activateWindow() { focused = true; }
    virtual void showMaximized() { visible = true; needs_repaint = true; }
    virtual void showMinimized() {}
    virtual void showFullScreen() { visible = true; needs_repaint = true; }
    virtual void showNormal() { visible = true; needs_repaint = true; }
    virtual void update() { needs_repaint = true; }
    virtual void repaint() { needs_repaint = true; }
    virtual int width() const { return widget_width; }
    virtual int height() const { return widget_height; }
    virtual int x() const { return 0; }
    virtual int y() const { return 0; }
    virtual QPoint pos() const { return QPoint(x(), y()); }
    virtual QPoint mapToParent(const QPoint& p) const { return p; }
    struct QWindow {
        QScreen* screen() const { static QScreen s; return &s; }
    };
    QString widget_title;
    virtual QString windowTitle() const { return widget_title; }
    virtual void setWindowTitle(const QString& t) { widget_title = t; }
    virtual bool isFullScreen() const { return false; }
    virtual bool isMaximized() const { return false; }
    virtual void setWindowState(int) {}
    virtual int windowState() const { return 0; }
    virtual Qt::WindowFlags windowFlags() const { return Qt::WindowFlags(); }
    virtual void setWindowFlags(int) {}
    virtual void changeEvent(QEvent*) {}
    virtual QWidget* window() { return this; }
    virtual QWidget* topLevelWidget() { return this; }
    virtual QWindow* windowHandle() const { static QWindow w; return &w; }
    virtual bool event(QEvent*) { return false; }
    virtual bool hasFocus() const { return focused; }
    virtual void setFont(const QFont&) {}
    virtual void setStyleSheet(const QString&) {}
    virtual void setLayout(QLayout*) {}
    virtual void stackUnder(QWidget*) {}
    virtual void setCentralWidget(QWidget*) {}
    virtual void grabGesture(int, int = 0) {}
    virtual void setMouseTracking(bool) {}
    virtual void setAcceptDrops(bool) {}
    virtual void setAttribute(int, bool = true) {}
    virtual QByteArray saveGeometry() const { return QByteArray(); }
    virtual bool restoreGeometry(const QByteArray&) { return true; }
    virtual QRect geometry() const { return rect(); }
    virtual QSize size() const { return QSize(widget_width, widget_height); }
    float dpi_scale = 1.0f;
    virtual float devicePixelRatioF() const { return dpi_scale; }
    virtual float devicePixelRatio() const { return dpi_scale; }
    virtual void makeCurrent() {}
    virtual void doneCurrent() {}
    virtual void setCursor(int) {}
    virtual void unsetCursor() {}
    virtual QScreen* screen() const { static QScreen s; return &s; }
    virtual QWidget* parentWidget() const { return parent_w; }
    virtual void move(int x, int y) {}
    virtual void move(const QPoint&) {}
    virtual void resize(int w, int h) { widget_width = w; widget_height = h; }
    virtual void resize(const QSize& s) { widget_width = s.width(); widget_height = s.height(); }
    virtual void setFixedSize(int w, int h) { resize(w, h); }
    virtual void setFixedSize(const QSize& s) { resize(s); }
    virtual int logicalDpiX() const { return 96; }
    virtual int physicalDpiY() const { return 96; }
    inline int logicalDpiX() { return 96; }
    inline int physicalDpiY() { return 96; }
    void installEventFilter(QObject*) {}
    virtual void setGeometry(int x, int y, int w, int h) { widget_width = w; widget_height = h; }
    virtual void setGeometry(const QRect& r) { widget_width = r.width(); widget_height = r.height(); }
    virtual QRect rect() const { return QRect(0, 0, widget_width, widget_height); }

    virtual void resizeEvent(QResizeEvent*) {}
    virtual void mouseMoveEvent(QMouseEvent*) {}
    virtual void mousePressEvent(QMouseEvent*) {}
    virtual void mouseReleaseEvent(QMouseEvent*) {}
    virtual void wheelEvent(QWheelEvent*) {}
    virtual QPoint mapFromGlobal(const QPoint& p) const { return p; }
    virtual void keyPressEvent(QKeyEvent*) {}
    virtual void keyReleaseEvent(QKeyEvent*) {}
};

inline QWidget* get_top_level_widget(QWidget* w) { return w; }

class QCursor {
public:
    static QPoint pos() {
        int x = 0, y = 0;
        SDL_GetMouseState(&x, &y);
        return QPoint(x, y);
    }
};

class QProcess {
public:
    static QStringList splitCommand(const QString& cmd) {
        QStringList args;
        std::string s = cmd.toStdString();
        std::string cur;
        bool in_single = false, in_double = false;
        for (size_t i = 0; i < s.size(); ++i) {
            char c = s[i];
            if (c == '\'' && !in_double) {
                in_single = !in_single;
            } else if (c == '"' && !in_single) {
                in_double = !in_double;
            } else if (c == '\\' && !in_single && i + 1 < s.size()) {
                cur.push_back(s[++i]);
            } else if (std::isspace(static_cast<unsigned char>(c)) && !in_single && !in_double) {
                if (!cur.empty()) {
                    args.push_back(QString::fromStdString(cur));
                    cur.clear();
                }
            } else {
                cur.push_back(c);
            }
        }
        if (!cur.empty()) args.push_back(QString::fromStdString(cur));
        return args;
    }
    static bool startDetached(const QString& program, const QStringList& arguments = {}) {
        std::string prog = program.toStdString();
        if (prog.empty()) return false;
        std::vector<std::string> argv_store;
        argv_store.push_back(prog);
        for (const auto& a : arguments) {
            argv_store.push_back(a.toStdString());
        }
        std::vector<char*> argv;
        argv.reserve(argv_store.size() + 1);
        for (auto& s : argv_store) argv.push_back(s.data());
        argv.push_back(nullptr);

        // Double-fork + O_CLOEXEC error pipe so detached child is reaped (no zombies)
        // AND execvp() failures are accurately reported back as false.
        int err_pipe[2] = { -1, -1 };
        if (::pipe2(err_pipe, O_CLOEXEC) != 0) return false;

        pid_t pid = ::fork();
        if (pid < 0) {
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
            return false;
        }
        if (pid == 0) {
            ::close(err_pipe[0]);
            ::setsid();
            pid_t grand = ::fork();
            if (grand == 0) {
                ::execvp(prog.c_str(), argv.data());
                int err = errno;
                ssize_t w = ::write(err_pipe[1], &err, sizeof(err));
                (void)w;
                ::_exit(127);
            }
            if (grand < 0) {
                int err = errno;
                ssize_t w = ::write(err_pipe[1], &err, sizeof(err));
                (void)w;
            }
            ::close(err_pipe[1]);
            ::_exit(0);
        }
        ::close(err_pipe[1]);
        int status = 0;
        ::waitpid(pid, &status, 0);
        int child_err = 0;
        ssize_t n = ::read(err_pipe[0], &child_err, sizeof(child_err));
        ::close(err_pipe[0]);
        return n == 0;
    }
};

struct QColor {
    float r = 0, g = 0, b = 0, a = 1;
    QColor() = default;
    QColor(int red, int green, int blue, int alpha = 255)
        : r(red / 255.0f), g(green / 255.0f), b(blue / 255.0f), a(alpha / 255.0f) {}
    QColor(float red, float green, float blue, float alpha = 1.0f)
        : r(red), g(green), b(blue), a(alpha) {}
    int red() const { return static_cast<int>(r * 255); }
    int green() const { return static_cast<int>(g * 255); }
    int blue() const { return static_cast<int>(b * 255); }
    int alpha() const { return static_cast<int>(a * 255); }
    float redF() const { return r; }
    float greenF() const { return g; }
    float blueF() const { return b; }
    float alphaF() const { return a; }
    void setAlphaF(float alpha) { a = alpha; }
    static QColor fromRgb(int r, int g, int b, int a = 255) { return QColor(r, g, b, a); }
    static QColor fromRgbF(float r, float g, float b, float a = 1.0f) { return QColor(r, g, b, a); }
};

inline QColor convert_float3_to_qcolor(const float* f) {
    return QColor(f[0], f[1], f[2]);
}

inline QColor convert_float4_to_qcolor(const float* f) {
    return QColor(f[0], f[1], f[2], f[3]);
}

inline void convert_qcolor_to_float3(const QColor& color, float* out) {
    if (out) {
        out[0] = color.redF();
        out[1] = color.greenF();
        out[2] = color.blueF();
    }
}

inline void convert_qcolor_to_float4(const QColor& color, float* out) {
    if (out) {
        out[0] = color.redF();
        out[1] = color.greenF();
        out[2] = color.blueF();
        out[3] = color.alphaF();
    }
}

struct QFont {
    enum StyleHint { Monospace = 1, Serif = 2, SansSerif = 3, TypeWriter = 4 };
    QFont() = default;
    QFont(const QString&, int = 12) {}
    void setPointSize(int) {}
    void setPointSizeF(float) {}
    void setPixelSize(int) {}
    void setBold(bool) {}
    void setStyleHint(StyleHint) {}
};

inline QFont QGuiApplication::font() { return QFont(); }

struct QPainterBackend {
    virtual ~QPainterBackend() = default;
    virtual void draw_rect(float x, float y, float w, float h,
                           float r, float g, float b, float a,
                           int viewport_w, int viewport_h) = 0;
    virtual void draw_text(const std::wstring& text, float x, float y,
                           float r, float g, float b, float a,
                           int viewport_w, int viewport_h) = 0;
    virtual void draw_rgba(const uint8_t* rgba, int img_w, int img_h,
                           float x, float y, float w, float h, float alpha,
                           int viewport_w, int viewport_h) = 0;
    virtual float measure_text(const std::wstring& text) = 0;
    virtual int font_height() const = 0;
    virtual int font_ascent() const = 0;
};

struct QBrush {
    QColor c;
    QBrush() = default;
    QBrush(const QColor& color) : c(color) {}
};

struct QPen {
    QColor c;
    Qt::PenStyle s = Qt::SolidLine;
    QPen() = default;
    QPen(const QColor& color) : c(color) {}
    QPen(Qt::PenStyle style) : s(style) {}
};

class QPainter;

class QIcon {
public:
    QIcon() = default;
    QIcon(const QString&) {}
    bool isNull() const { return true; }
    void paint(QPainter*, const QRect&) const {}
    void paint(QPainter*, int, int, int, int) const {}
};

class QImage {
public:
    int w = 0, h = 0;
    std::vector<uint8_t> data;
    QImage() = default;
    QImage(int width, int height) : w(width), h(height), data(width * height * 4, 0) {}
    int width() const { return w; }
    int height() const { return h; }
    bool isNull() const { return w == 0 || h == 0; }
    uint8_t* bits() { return data.data(); }
    const uint8_t* bits() const { return data.data(); }
};

class QPainter {
public:
    struct State {
        QFont font;
        QPen pen;
        QBrush brush;
        QBrush bg;
        int bg_mode = Qt::TransparentMode;
        float opacity = 1.0f;
    };

    static inline QPainterBackend* active_backend = nullptr;
    static inline int active_viewport_w = 0;
    static inline int active_viewport_h = 0;
    static inline float active_dpi_scale = 1.0f;

    static void set_active_backend(QPainterBackend* backend, int vw, int vh, float scale = 1.0f) {
        active_backend = backend;
        active_viewport_w = vw;
        active_viewport_h = vh;
        active_dpi_scale = (scale > 0.0f) ? scale : 1.0f;
    }

    State st;
    std::vector<State> stack;
    QWidget* target_widget = nullptr;
    bool in_native = false;

    QPainter() = default;
    explicit QPainter(QWidget* w) : target_widget(w) {}

    void beginNativePainting() { in_native = true; }
    void endNativePainting() { in_native = false; }

    QFont font() const { return st.font; }
    void setFont(const QFont& f = {}) { st.font = f; }
    QPen pen() const { return st.pen; }
    void setPen(const QPen& p = {}) { st.pen = p; }
    void setPen(const QColor& c) { st.pen.c = c; }
    void setPen(Qt::PenStyle s) { st.pen.s = s; }
    QBrush background() const { return st.bg; }
    void setBackground(const QBrush& b = {}) { st.bg = b; }
    void setBackground(const QColor& c) { st.bg = QBrush(c); }
    void setBackgroundMode(int m) { st.bg_mode = m; }
    void setBrush(const QBrush& b = {}) { st.brush = b; }
    void setBrush(const QColor& c) { st.brush = QBrush(c); }
    void setOpacity(float o) { st.opacity = o; }

    void save() { stack.push_back(st); }
    void restore() {
        if (!stack.empty()) {
            st = stack.back();
            stack.pop_back();
        }
    }

    int vp_w() const {
        if (active_viewport_w > 0) return active_viewport_w;
        return target_widget ? target_widget->width() : 1024;
    }
    int vp_h() const {
        if (active_viewport_h > 0) return active_viewport_h;
        return target_widget ? target_widget->height() : 768;
    }

    void fillRect(int x, int y, int w, int h, const QColor& c = {}) {
        if (!active_backend || in_native || w <= 0 || h <= 0) return;
        float s = active_dpi_scale;
        active_backend->draw_rect(x * s, y * s, w * s, h * s,
                                  c.r, c.g, c.b, c.a * st.opacity,
                                  vp_w(), vp_h());
    }
    void fillRect(const QRect& r, const QColor& c = {}) {
        fillRect(r.x(), r.y(), r.width(), r.height(), c);
    }

    void drawRect(int x, int y, int w, int h) {
        if (!active_backend || in_native || w <= 0 || h <= 0) return;
        float s = active_dpi_scale;
        float t = std::max(1.0f, s);
        float fx = x * s, fy = y * s, fw = w * s, fh = h * s;
        float a = st.pen.c.a * st.opacity;
        active_backend->draw_rect(fx, fy, fw, t, st.pen.c.r, st.pen.c.g, st.pen.c.b, a, vp_w(), vp_h());
        active_backend->draw_rect(fx, fy + fh - t, fw, t, st.pen.c.r, st.pen.c.g, st.pen.c.b, a, vp_w(), vp_h());
        active_backend->draw_rect(fx, fy, t, fh, st.pen.c.r, st.pen.c.g, st.pen.c.b, a, vp_w(), vp_h());
        active_backend->draw_rect(fx + fw - t, fy, t, fh, st.pen.c.r, st.pen.c.g, st.pen.c.b, a, vp_w(), vp_h());
    }
    void drawRect(const QRect& r) {
        drawRect(r.x(), r.y(), r.width(), r.height());
    }

    void drawLine(int x1, int y1, int x2, int y2) {
        if (!active_backend || in_native) return;
        int min_x = std::min(x1, x2), max_x = std::max(x1, x2);
        int min_y = std::min(y1, y2), max_y = std::max(y1, y2);
        int w = std::max(1, max_x - min_x);
        int h = std::max(1, max_y - min_y);
        fillRect(min_x, min_y, w, h, st.pen.c);
    }
    void drawLine(const QPoint& a, const QPoint& b) {
        drawLine(a.x(), a.y(), b.x(), b.y());
    }

    void drawText(int x, int y, const QString& text) {
        if (!active_backend || in_native || text.isEmpty()) return;
        std::wstring ws = text.toStdWString();
        float s = active_dpi_scale;
        float fx = x * s;
        float fy = y * s;
        int fh = active_backend->font_height();
        int asc = active_backend->font_ascent();
        if (st.bg_mode == Qt::OpaqueMode) {
            float tw = active_backend->measure_text(ws);
            active_backend->draw_rect(fx - 2.0f, fy - static_cast<float>(asc) - 1.0f,
                                      tw + 4.0f, static_cast<float>(fh) + 2.0f,
                                      st.bg.c.r, st.bg.c.g, st.bg.c.b, st.bg.c.a * st.opacity,
                                      vp_w(), vp_h());
        }
        active_backend->draw_text(ws, fx, fy,
                                  st.pen.c.r, st.pen.c.g, st.pen.c.b, st.pen.c.a * st.opacity,
                                  vp_w(), vp_h());
    }
    void drawText(const QPoint& pt, const QString& text) {
        drawText(pt.x(), pt.y(), text);
    }
    void drawText(const QRect& rect, int flags, const QString& text, QRect* boundingRect = nullptr) {
        if (!active_backend || in_native || text.isEmpty()) return;
        std::wstring ws = text.toStdWString();
        std::vector<std::wstring> lines;
        size_t start = 0;
        while (start <= ws.size()) {
            size_t nl = ws.find(L'\n', start);
            if (nl == std::wstring::npos) {
                lines.push_back(ws.substr(start));
                break;
            }
            lines.push_back(ws.substr(start, nl - start));
            start = nl + 1;
        }
        float s = active_dpi_scale;
        int fh = active_backend->font_height();
        int asc = active_backend->font_ascent();
        float line_step = static_cast<float>(fh + 3);
        float total_h = line_step * static_cast<float>(lines.size());
        float rx = rect.x() * s;
        float ry = rect.y() * s;
        float rw = rect.width() * s;
        float rh = rect.height() * s;
        float start_y = ry + static_cast<float>(asc);
        if (flags & Qt::AlignVCenter) {
            start_y = ry + (rh - total_h) * 0.5f + static_cast<float>(asc);
        } else if (flags & Qt::AlignBottom) {
            start_y = ry + rh - total_h + static_cast<float>(asc);
        }
        float max_w = 0.0f;
        for (size_t i = 0; i < lines.size(); ++i) {
            float tw = active_backend->measure_text(lines[i]);
            if (tw > max_w) max_w = tw;
            float lx = rx;
            if (flags & Qt::AlignHCenter) {
                lx = rx + (rw - tw) * 0.5f;
            } else if (flags & Qt::AlignRight) {
                lx = rx + rw - tw;
            }
            float ly = start_y + static_cast<float>(i) * line_step;
            if (st.bg_mode == Qt::OpaqueMode) {
                active_backend->draw_rect(lx - 2.0f, ly - static_cast<float>(asc) - 1.0f,
                                          tw + 4.0f, static_cast<float>(fh) + 2.0f,
                                          st.bg.c.r, st.bg.c.g, st.bg.c.b, st.bg.c.a * st.opacity,
                                          vp_w(), vp_h());
            }
            active_backend->draw_text(lines[i], lx, ly,
                                      st.pen.c.r, st.pen.c.g, st.pen.c.b, st.pen.c.a * st.opacity,
                                      vp_w(), vp_h());
        }
        if (boundingRect) {
            *boundingRect = QRect(rect.x(), rect.y(),
                                  static_cast<int>(max_w / s),
                                  static_cast<int>(total_h / s));
        }
    }
    void drawText(int x, int y, int w, int h, int flags, const QString& text, QRect* boundingRect = nullptr) {
        drawText(QRect(x, y, w, h), flags, text, boundingRect);
    }
    void drawPixmap(int x, int y, const RawPixmap& pm) {
        if (!active_backend || in_native) return;
        float s = active_dpi_scale;
        draw_raw_pixmap_via_backend(active_backend, pm, x * s, y * s,
                                    static_cast<float>(vp_w()), static_cast<float>(vp_h()),
                                    st.opacity, vp_w(), vp_h());
    }
    void drawPixmap(const QRect& r, const RawPixmap& pm) {
        if (!active_backend || in_native || r.width() <= 0 || r.height() <= 0) return;
        float s = active_dpi_scale;
        draw_raw_pixmap_via_backend(active_backend, pm,
                                    r.x() * s, r.y() * s, r.width() * s, r.height() * s,
                                    st.opacity, vp_w(), vp_h());
    }
    void drawImage(int x, int y, const QImage& img) {
        if (!active_backend || in_native || img.isNull()) return;
        float s = active_dpi_scale;
        active_backend->draw_rgba(img.bits(), img.width(), img.height(),
                                  x * s, y * s, img.width() * s, img.height() * s,
                                  st.opacity, vp_w(), vp_h());
    }
};

struct QFontMetrics {
    QFontMetrics(const QFont&) {}
    int width(const QString& s) const {
        if (QPainter::active_backend) {
            return static_cast<int>(QPainter::active_backend->measure_text(s.toStdWString()) / QPainter::active_dpi_scale);
        }
        return static_cast<int>(s.size()) * 8;
    }
    int horizontalAdvance(const QString& s) const { return width(s); }
    int height() const {
        if (QPainter::active_backend) {
            return static_cast<int>(QPainter::active_backend->font_height() / QPainter::active_dpi_scale);
        }
        return 14;
    }
    QRect boundingRect(const QString& s) const { return QRect(0, 0, width(s), height()); }
};

class QAction : public QObject {
public:
    static inline void* triggered = nullptr;
    QString txt;
    QAction(const QString& t = QString(), QObject* parent = nullptr) : txt(t) {}
};

class QMenu : public QWidget {
public:
    QMenu(QWidget* parent = nullptr) : QWidget(parent) {}
    QMenu(const QString& title, QWidget* parent = nullptr) : QWidget(parent) {}
    void addSeparator() {}
    QAction* addAction(const QString& text) { return new QAction(text, this); }
    QAction* addAction(const char* text) { return new QAction(QString(text), this); }
    void addAction(QAction* a) {}
    QMenu* addMenu(const QString& title) { return new QMenu(title, this); }
    QMenu* addMenu(const char* title) { return new QMenu(QString(title), this); }
    void addMenu(QMenu* m) {}
    void exec(const QPoint& = QPoint()) {}
};

class QMenuBar : public QWidget {
public:
    QMenuBar(QWidget* parent = nullptr) : QWidget(parent) {}
    QMenu* addMenu(const QString& title) { return new QMenu(title, this); }
    QMenu* addMenu(const char* title) { return new QMenu(QString(title), this); }
};
struct QJSValue {
    bool isError() const { return false; }
    QString toString() const { return QString(); }
    template<typename... Args>
    void setProperty(Args&&...) {}
};

class QJSEngine {
public:
    enum Extension { ConsoleExtension = 1 };
    enum ObjectOwnership { CppOwnership = 1 };
    void installExtensions(int = 0) {}
    QJSValue newQObject(void*) { return QJSValue(); }
    void setObjectOwnership(void*, int = 0) {}
    QJSValue globalObject() { return QJSValue(); }
    QJSValue newObject() { return QJSValue(); }
    void collectGarbage() {}
    template<typename... Args>
    QJSValue evaluate(Args&&...) { return QJSValue(); }
};
class QTabletEvent : public QEvent {
public:
    QPoint pos() const { return QPoint(); }
    float pressure() const { return 0.0f; }
};

template<typename K, typename V>
using QMap = std::map<K, V>;

class QTime {
    int64_t ms = 0;
public:
    QTime() : ms(0) {}
    explicit QTime(int64_t m) : ms(m) {}

    static QTime currentTime() {
        return QTime(static_cast<int64_t>(SDL_GetTicks64()));
    }
    int elapsed() const {
        return static_cast<int>(SDL_GetTicks64() - ms);
    }
    int msecsTo(const QTime& other) const {
        return static_cast<int>(other.ms - ms);
    }
    bool operator<(const QTime& o) const { return ms < o.ms; }
    bool operator>(const QTime& o) const { return ms > o.ms; }
    bool operator==(const QTime& o) const { return ms == o.ms; }
};

class MainWidget;
struct UIRect;

class QAbstractItemModel;

class QModelIndex {
public:
    int r = -1, c = -1;
    void* p = nullptr;
    const QAbstractItemModel* m = nullptr;
    QModelIndex() = default;
    QModelIndex(int row, int col, void* ptr = nullptr, const QAbstractItemModel* model = nullptr)
        : r(row), c(col), p(ptr), m(model) {}
    int row() const { return r; }
    int column() const { return c; }
    bool isValid() const { return r >= 0 && c >= 0; }
    void* internalPointer() const { return p; }
    quintptr internalId() const { return reinterpret_cast<quintptr>(p); }
    const QAbstractItemModel* model() const { return m; }
    inline QModelIndex parent() const;
    inline QModelIndex sibling(int row, int column) const;
    inline GenericValue data(int role = 0) const;
    bool operator<(const QModelIndex& o) const {
        if (r != o.r) return r < o.r;
        if (c != o.c) return c < o.c;
        if (p != o.p) return p < o.p;
        return m < o.m;
    }
    bool operator==(const QModelIndex& o) const {
        return r == o.r && c == o.c && p == o.p && m == o.m;
    }
    bool operator!=(const QModelIndex& o) const {
        return !(*this == o);
    }
};

using QModelIndexList = std::vector<QModelIndex>;

class QAbstractItemModel {
public:
    virtual ~QAbstractItemModel() = default;
    virtual int rowCount(const QModelIndex& parent = QModelIndex()) const { return 0; }
    virtual int columnCount(const QModelIndex& parent = QModelIndex()) const { return 0; }
    virtual QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const {
        if (row < 0 || column < 0) return QModelIndex();
        return QModelIndex(row, column, nullptr, this);
    }
    virtual bool hasIndex(int row, int col, const QModelIndex& parent = QModelIndex()) const {
        return row >= 0 && col >= 0 && row < rowCount(parent) && col < std::max(1, columnCount(parent));
    }
    virtual QModelIndex parent(const QModelIndex& child) const { return QModelIndex(); }
    virtual GenericValue data(const QModelIndex& index, int role = 0) const { return GenericValue(); }
    virtual bool setData(const QModelIndex& index, const GenericValue& value, int role = 0) { return false; }
    virtual QModelIndex mapToSource(const QModelIndex& proxyIndex) const { return proxyIndex; }
    virtual QModelIndex mapFromSource(const QModelIndex& sourceIndex) const { return sourceIndex; }
    virtual void sort(int column, int order = 0) {}
    virtual void invalidate() {}
    virtual void layoutChanged() {}
    virtual bool removeRow(int row, const QModelIndex& parent = QModelIndex()) { return false; }
};

inline QModelIndex QModelIndex::parent() const {
    return (isValid() && m) ? m->parent(*this) : QModelIndex();
}
inline QModelIndex QModelIndex::sibling(int row, int column) const {
    return m ? m->index(row, column, parent()) : QModelIndex(row, column);
}
inline GenericValue QModelIndex::data(int role) const {
    return (isValid() && m) ? m->data(*this, role) : GenericValue();
}

class QSortFilterProxyModel : public QAbstractItemModel {
public:
    struct ProxyNode {
        QModelIndex source_index;
        ProxyNode* parent_node = nullptr;
        int proxy_row = 0;
        std::vector<ProxyNode*> children;
        ~ProxyNode() {
            for (auto* ch : children) delete ch;
        }
    };

    QAbstractItemModel* src_model = nullptr;
    QString filter_fixed;
    QString filter_regex_pat;
    int filter_case = Qt::CaseInsensitive;
    int sort_case = Qt::CaseInsensitive;
    int filter_col = 0;
    bool recursive_filtering = false;
    bool dynamic_sort_filter = false;
    int last_sort_col = -1;
    int last_sort_order = 0;
    mutable ProxyNode root_node;
    mutable bool cache_dirty = true;

    ~QSortFilterProxyModel() override = default;

    void clear_tree() const {
        for (auto* ch : root_node.children) delete ch;
        root_node.children.clear();
        root_node.source_index = QModelIndex();
        root_node.parent_node = nullptr;
    }

    bool row_or_descendant_accepted(int source_row, const QModelIndex& source_parent) const {
        if (filterAcceptsRow(source_row, source_parent)) return true;
        if (!recursive_filtering || !src_model) return false;
        QModelIndex child_parent = src_model->index(source_row, 0, source_parent);
        int n_ch = src_model->rowCount(child_parent);
        for (int i = 0; i < n_ch; ++i) {
            if (row_or_descendant_accepted(i, child_parent)) return true;
        }
        return false;
    }

    void build_subtree(ProxyNode* pnode, const QModelIndex& src_parent) const {
        if (!src_model) return;
        int n = src_model->rowCount(src_parent);
        for (int r = 0; r < n; ++r) {
            if (row_or_descendant_accepted(r, src_parent)) {
                auto* node = new ProxyNode();
                node->source_index = src_model->index(r, 0, src_parent);
                node->parent_node = pnode;
                node->proxy_row = static_cast<int>(pnode->children.size());
                pnode->children.push_back(node);
                if (src_model->rowCount(node->source_index) > 0) {
                    build_subtree(node, node->source_index);
                }
            }
        }
        if (last_sort_col >= 0 && pnode->children.size() > 1) {
            int col = last_sort_col;
            int order = last_sort_order;
            std::stable_sort(pnode->children.begin(), pnode->children.end(),
                [this, col, order](const ProxyNode* a, const ProxyNode* b) {
                    QModelIndex la = src_model->index(a->source_index.row(), col, a->source_index.parent());
                    QModelIndex rb = src_model->index(b->source_index.row(), col, b->source_index.parent());
                    return order == 0 ? lessThan(la, rb) : lessThan(rb, la);
                });
            for (size_t i = 0; i < pnode->children.size(); ++i) {
                pnode->children[i]->proxy_row = static_cast<int>(i);
            }
        }
    }

    void ensure_built() const {
        if (!cache_dirty) return;
        cache_dirty = false;
        clear_tree();
        if (src_model) {
            build_subtree(&root_node, QModelIndex());
        }
    }

    const ProxyNode* node_for_index(const QModelIndex& idx) const {
        if (!idx.isValid()) return &root_node;
        if (idx.model() == this && idx.internalPointer()) {
            return static_cast<const ProxyNode*>(idx.internalPointer());
        }
        return &root_node;
    }

    virtual void setSourceModel(QAbstractItemModel* sourceModel) {
        src_model = sourceModel;
        cache_dirty = true;
    }
    virtual QAbstractItemModel* sourceModel() const { return src_model; }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        if (!src_model) return 0;
        ensure_built();
        const ProxyNode* pnode = node_for_index(parent);
        return static_cast<int>(pnode->children.size());
    }
    int columnCount(const QModelIndex& parent = QModelIndex()) const override {
        if (!src_model) return 0;
        return src_model->columnCount(mapToSource(parent));
    }
    QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
        if (!src_model || row < 0 || column < 0) return QModelIndex();
        ensure_built();
        const ProxyNode* pnode = node_for_index(parent);
        if (row >= static_cast<int>(pnode->children.size())) return QModelIndex();
        return QModelIndex(row, column, pnode->children[row], this);
    }
    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid() || child.model() != this || !child.internalPointer()) return QModelIndex();
        const ProxyNode* node = static_cast<const ProxyNode*>(child.internalPointer());
        if (!node->parent_node || node->parent_node == &root_node) return QModelIndex();
        return QModelIndex(node->parent_node->proxy_row, 0, node->parent_node, this);
    }
    GenericValue data(const QModelIndex& idx, int role = 0) const override {
        if (!src_model || !idx.isValid()) return GenericValue();
        QModelIndex src = mapToSource(idx);
        return src.isValid() ? src_model->data(src, role) : GenericValue();
    }
    bool setData(const QModelIndex& idx, const GenericValue& value, int role = 0) override {
        if (!src_model || !idx.isValid()) return false;
        return src_model->setData(mapToSource(idx), value, role);
    }
    QModelIndex mapToSource(const QModelIndex& proxyIndex) const override {
        if (!proxyIndex.isValid() || !src_model) return QModelIndex();
        if (proxyIndex.model() == src_model) return proxyIndex;
        if (proxyIndex.model() == this && proxyIndex.internalPointer()) {
            const ProxyNode* node = static_cast<const ProxyNode*>(proxyIndex.internalPointer());
            if (proxyIndex.column() == 0) return node->source_index;
            return src_model->index(node->source_index.row(), proxyIndex.column(), node->source_index.parent());
        }
        return src_model->index(proxyIndex.row(), proxyIndex.column());
    }
    QModelIndex mapFromSource(const QModelIndex& sourceIndex) const override {
        if (!sourceIndex.isValid() || !src_model) return QModelIndex();
        ensure_built();
        std::function<QModelIndex(const ProxyNode*)> find_rec = [&](const ProxyNode* p) -> QModelIndex {
            for (const ProxyNode* ch : p->children) {
                if (ch->source_index.row() == sourceIndex.row() &&
                    ch->source_index.parent() == sourceIndex.parent()) {
                    return QModelIndex(ch->proxy_row, sourceIndex.column(), const_cast<ProxyNode*>(ch), this);
                }
                QModelIndex sub = find_rec(ch);
                if (sub.isValid()) return sub;
            }
            return QModelIndex();
        };
        return find_rec(&root_node);
    }
    bool removeRow(int row, const QModelIndex& parent = QModelIndex()) override {
        if (!src_model) return false;
        QModelIndex pidx = index(row, 0, parent);
        if (!pidx.isValid()) return false;
        QModelIndex sidx = mapToSource(pidx);
        bool ok = src_model->removeRow(sidx.row(), sidx.parent());
        cache_dirty = true;
        return ok;
    }

    virtual bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const {
        if (!src_model) return false;
        QString pat = !filter_fixed.isEmpty() ? filter_fixed : filter_regex_pat;
        if (pat.isEmpty()) return true;
        auto match_col = [&](int c) -> bool {
            QModelIndex idx = src_model->index(source_row, c, source_parent);
            QString val = src_model->data(idx, filterRole()).toString();
            if (filter_case == Qt::CaseInsensitive) {
                return val.toLower().contains(pat.toLower());
            }
            return val.contains(pat);
        };
        if (filter_col < 0) {
            int cols = std::max(1, src_model->columnCount(source_parent));
            for (int c = 0; c < cols; ++c) {
                if (match_col(c)) return true;
            }
            return false;
        }
        return match_col(filter_col);
    }
    virtual bool lessThan(const QModelIndex& source_left, const QModelIndex& source_right) const {
        if (!src_model) return false;
        QString l = src_model->data(source_left).toString();
        QString r = src_model->data(source_right).toString();
        if (sort_case == Qt::CaseInsensitive) return l.toLower() < r.toLower();
        return l < r;
    }
    virtual void setFilterFixedString(const QString& s) { filter_fixed = s; cache_dirty = true; }
    virtual void setFilterRegularExpression(const QString& s) { filter_regex_pat = s; cache_dirty = true; }
    virtual QRegularExpression filterRegularExpression() const { return QRegularExpression(filter_regex_pat); }
    virtual void setFilterCaseSensitivity(int cs) { filter_case = cs; cache_dirty = true; }
    virtual void setSortCaseSensitivity(int cs) { sort_case = cs; cache_dirty = true; }
    virtual void setFilterKeyColumn(int col) { filter_col = col; cache_dirty = true; }
    virtual int filterKeyColumn() const { return filter_col; }
    virtual int filterRole() const { return 0; }
    virtual void setRecursiveFilteringEnabled(bool enabled) { recursive_filtering = enabled; cache_dirty = true; }
    virtual void setDynamicSortFilter(bool enabled) { dynamic_sort_filter = enabled; }
    void invalidate() override { cache_dirty = true; }
    void sort(int column, int order = 0) override {
        last_sort_col = column;
        last_sort_order = order;
        cache_dirty = true;
        ensure_built();
    }
};

class QStandardItem {
public:
    QString txt;
    GenericValue val;
    bool has_custom_val = false;
    QStandardItem* parent_item = nullptr;
    int item_row = 0;
    int item_col = 0;
    std::vector<std::vector<QStandardItem*>> child_rows;

    QStandardItem() = default;
    QStandardItem(const QString& text) : txt(text) {}
    ~QStandardItem() { clear_children(); }

    void clear_children() {
        for (auto& r : child_rows) {
            for (auto* it : r) delete it;
        }
        child_rows.clear();
    }
    QString text() const { return txt; }
    void setText(const QString& text) { txt = text; }
    void setTextAlignment(int) {}
    GenericValue data(int role = 0) const {
        if (role == 0) return GenericValue(txt);
        return has_custom_val ? val : GenericValue(txt);
    }
    void setData(const GenericValue& v, int role = 257) {
        if (role == 0) txt = v.toString();
        val = v;
        has_custom_val = true;
    }
    void appendRow(QStandardItem* item) {
        if (!item) return;
        item->parent_item = this;
        item->item_row = static_cast<int>(child_rows.size());
        item->item_col = 0;
        child_rows.push_back({ item });
    }
    void appendRow(const std::vector<QStandardItem*>& items) {
        if (items.empty()) return;
        int r = static_cast<int>(child_rows.size());
        for (size_t c = 0; c < items.size(); ++c) {
            if (items[c]) {
                items[c]->parent_item = this;
                items[c]->item_row = r;
                items[c]->item_col = static_cast<int>(c);
            }
        }
        child_rows.push_back(items);
    }
    void setEditable(bool) {}
    void setSelectable(bool) {}
    void setEnabled(bool) {}
    int rowCount() const { return static_cast<int>(child_rows.size()); }
    int columnCount() const {
        int max_c = 0;
        for (const auto& r : child_rows) {
            if (static_cast<int>(r.size()) > max_c) max_c = static_cast<int>(r.size());
        }
        return max_c;
    }
    QStandardItem* child(int row, int column = 0) const {
        if (row < 0 || row >= static_cast<int>(child_rows.size())) return nullptr;
        if (column < 0 || column >= static_cast<int>(child_rows[row].size())) return nullptr;
        return child_rows[row][column];
    }
};

class QStandardItemModel : public QAbstractItemModel {
public:
    mutable QStandardItem root_item;
    int fixed_cols = 0;

    QStandardItemModel(QWidget* parent = nullptr) {}
    QStandardItemModel(int rows, int cols, QWidget* parent = nullptr) : fixed_cols(cols) {
        for (int r = 0; r < rows; ++r) {
            std::vector<QStandardItem*> row_items;
            for (int c = 0; c < std::max(1, cols); ++c) row_items.push_back(new QStandardItem());
            root_item.appendRow(row_items);
        }
    }

    QStandardItem* item_from_index(const QModelIndex& idx) const {
        if (!idx.isValid()) return &root_item;
        if (idx.model() == this && idx.internalPointer()) {
            return static_cast<QStandardItem*>(idx.internalPointer());
        }
        return root_item.child(idx.row(), idx.column());
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        const QStandardItem* p = item_from_index(parent);
        return p ? p->rowCount() : 0;
    }
    int columnCount(const QModelIndex& parent = QModelIndex()) const override {
        const QStandardItem* p = item_from_index(parent);
        int c = p ? p->columnCount() : 0;
        if (c == 0) c = fixed_cols;
        return c > 0 ? c : (root_item.rowCount() > 0 ? std::max(1, root_item.columnCount()) : 0);
    }
    QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override {
        const QStandardItem* p = item_from_index(parent);
        if (!p || row < 0 || column < 0 || row >= p->rowCount()) return QModelIndex();
        QStandardItem* ch = p->child(row, column);
        if (!ch && column == 0) return QModelIndex();
        return QModelIndex(row, column, ch, this);
    }
    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid()) return QModelIndex();
        QStandardItem* it = item_from_index(child);
        if (!it || !it->parent_item || it->parent_item == &root_item) return QModelIndex();
        QStandardItem* p = it->parent_item;
        return QModelIndex(p->item_row, 0, p, this);
    }
    GenericValue data(const QModelIndex& idx, int role = 0) const override {
        if (!idx.isValid()) return GenericValue();
        QStandardItem* it = item_from_index(idx);
        return it ? it->data(role) : GenericValue();
    }
    bool setData(const QModelIndex& idx, const GenericValue& value, int role = 0) override {
        if (!idx.isValid()) return false;
        QStandardItem* it = item_from_index(idx);
        if (!it) return false;
        it->setData(value, role);
        return true;
    }
    bool removeRow(int row, const QModelIndex& parent = QModelIndex()) override {
        QStandardItem* p = item_from_index(parent);
        if (!p || row < 0 || row >= p->rowCount()) return false;
        for (auto* it : p->child_rows[row]) delete it;
        p->child_rows.erase(p->child_rows.begin() + row);
        for (size_t r = static_cast<size_t>(row); r < p->child_rows.size(); ++r) {
            for (auto* it : p->child_rows[r]) {
                if (it) it->item_row = static_cast<int>(r);
            }
        }
        return true;
    }
    void appendRow(QStandardItem* item) { root_item.appendRow(item); }
    void appendRow(const std::vector<QStandardItem*>& its) { root_item.appendRow(its); }
    void clear() { root_item.clear_children(); }
    QStandardItem* item(int row, int col = 0) const { return root_item.child(row, col); }
    QStandardItem* invisibleRootItem() const { return &root_item; }
    void setHorizontalHeaderLabels(const QStringList& labels) {
        if (static_cast<int>(labels.size()) > fixed_cols) fixed_cols = static_cast<int>(labels.size());
    }
    void setHorizontalHeaderItem(int col, QStandardItem*) {
        if (col + 1 > fixed_cols) fixed_cols = col + 1;
    }
};

inline QStandardItemModel* create_table_model(const std::vector<std::vector<std::wstring>>& table) {
    auto* model = new QStandardItemModel();
    if (table.empty() || table[0].empty()) return model;
    size_t n_cols = table.size();
    size_t n_rows = table[0].size();
    model->fixed_cols = static_cast<int>(n_cols);
    for (size_t r = 0; r < n_rows; ++r) {
        std::vector<QStandardItem*> row_items;
        row_items.reserve(n_cols);
        for (size_t c = 0; c < n_cols; ++c) {
            std::wstring cell = (r < table[c].size()) ? table[c][r] : L"";
            row_items.push_back(new QStandardItem(QString::fromStdWString(cell)));
        }
        model->appendRow(row_items);
    }
    return model;
}
inline QStandardItemModel* create_table_model(const std::vector<std::wstring>& col0, const std::vector<std::wstring>& col1) {
    return create_table_model(std::vector<std::vector<std::wstring>>{ col0, col1 });
}

class QStringListModel : public QAbstractItemModel {
public:
    QStringList lst;
    QStringListModel(QWidget* parent = nullptr) {}
    QStringListModel(const QStringList& strings, QWidget* parent = nullptr) : lst(strings) {}
    void setStringList(const QStringList& strings) { lst = strings; }
    QStringList stringList() const { return lst; }
    int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        return parent.isValid() ? 0 : static_cast<int>(lst.size());
    }
    int columnCount(const QModelIndex& parent = QModelIndex()) const override {
        return parent.isValid() ? 0 : 1;
    }
    QModelIndex index(int row, int col = 0, const QModelIndex& parent = QModelIndex()) const override {
        if (parent.isValid() || row < 0 || row >= static_cast<int>(lst.size()) || col != 0) return QModelIndex();
        return QModelIndex(row, col, nullptr, this);
    }
    GenericValue data(const QModelIndex& idx, int role = 0) const override {
        if (!idx.isValid() || idx.row() < 0 || idx.row() >= static_cast<int>(lst.size())) return GenericValue();
        return GenericValue(lst[idx.row()]);
    }
};

class QItemSelectionModel {
public:
    enum SelectionFlag {
        NoUpdate = 0x0000,
        Clear = 0x0001,
        Select = 0x0002,
        Deselect = 0x0004,
        Toggle = 0x0008,
        Current = 0x0010,
        Rows = 0x0020,
        Columns = 0x0040,
        SelectCurrent = Select | Current,
        ToggleCurrent = Toggle | Current,
        ClearAndSelect = Clear | Select
    };
    QModelIndex cur_index;
    QModelIndexList sel_indexes;

    QModelIndex currentIndex() const { return cur_index; }
    void setCurrentIndex(const QModelIndex& idx, int flags = SelectCurrent) {
        cur_index = idx;
        if (flags & Clear) sel_indexes.clear();
        if (idx.isValid() && (flags == 0 || (flags & (Select | Current | Rows)))) {
            sel_indexes = { idx };
        }
    }
    void select(const QModelIndex& idx, int flags = Select) {
        if (flags & Clear) sel_indexes.clear();
        if (idx.isValid() && (flags & Select)) {
            if (std::find(sel_indexes.begin(), sel_indexes.end(), idx) == sel_indexes.end()) {
                sel_indexes.push_back(idx);
            }
            cur_index = idx;
        }
    }
    void clearSelection() { sel_indexes.clear(); cur_index = QModelIndex(); }
    bool hasSelection() const { return !sel_indexes.empty() || cur_index.isValid(); }
    QModelIndexList selectedRows(int = 0) const {
        if (!sel_indexes.empty()) return sel_indexes;
        return cur_index.isValid() ? QModelIndexList{ cur_index } : QModelIndexList{};
    }
    QModelIndexList selectedIndexes() const {
        return selectedRows();
    }
};

class QAbstractItemView : public QWidget {
public:
    enum SelectionMode { SingleSelection = 1, MultiSelection = 2, ExtendedSelection = 3 };
    enum SelectionBehavior { SelectItems = 0, SelectRows = 1, SelectColumns = 2 };
    enum EditTrigger { NoEditTriggers = 0, CurrentChanged = 1, DoubleClicked = 2 };
    enum ScrollHint { EnsureVisible = 0, PositionAtTop = 1, PositionAtBottom = 2, PositionAtCenter = 3 };
    enum ScrollMode { ScrollPerItem, ScrollPerPixel };

    std::function<void(const QModelIndex&)> activated;
    std::function<void(const QModelIndex&)> clicked;
    std::function<void(const QModelIndex&)> pressed;

    QAbstractItemModel* mdl = nullptr;
    QItemSelectionModel sel_model;
    QAbstractItemView(QWidget* parent = nullptr) : QWidget(parent) {}
    void setParent(QWidget* p) { parent_w = p; }
    QWidget* viewport() { return this; }
    virtual void setModel(QAbstractItemModel* model) {
        mdl = model;
        if (mdl && mdl->rowCount() > 0) {
            sel_model.setCurrentIndex(mdl->index(0, 0), QItemSelectionModel::ClearAndSelect);
        } else {
            sel_model.clearSelection();
        }
    }
    virtual QAbstractItemModel* model() const { return mdl; }
    virtual QItemSelectionModel* selectionModel() { return &sel_model; }
    virtual void setCurrentIndex(const QModelIndex& idx) {
        sel_model.setCurrentIndex(idx, QItemSelectionModel::ClearAndSelect);
    }
    virtual QModelIndex currentIndex() const { return sel_model.currentIndex(); }
    virtual void scrollTo(const QModelIndex&, int = 0) {}
    virtual void scrollToTop() {}
    virtual void scrollToBottom() {}
    virtual void setSelectionMode(int) {}
    virtual void setSelectionBehavior(int) {}
    virtual void setEditTriggers(int) {}
    virtual void setVerticalScrollMode(ScrollMode) {}
    virtual void setVerticalScrollMode(int) {}
    virtual void setHorizontalScrollMode(ScrollMode) {}
    virtual void setHorizontalScrollMode(int) {}
};

class QListView : public QAbstractItemView {
public:
    QListView(QWidget* parent = nullptr) : QAbstractItemView(parent) {}
};

class QHeaderView : public QWidget {
public:
    enum ResizeMode { Interactive, Fixed, Stretch, ResizeToContents };
    QHeaderView(int = 0, QWidget* parent = nullptr) : QWidget(parent) {}
    void setSectionResizeMode(int, int) {}
    void setSectionResizeMode(int, ResizeMode) {}
    void setSectionResizeMode(ResizeMode mode) { setSectionResizeMode(0, mode); }
    void setStretchLastSection(bool) {}
    void hide() {}
    void show() {}
    void setVisible(bool) {}
    void setResizeContentsPrecision(int) {}
    void resizeSections(int = 0) {}
};

class QTreeView : public QAbstractItemView {
public:
    QHeaderView hdr;
    QTreeView(QWidget* parent = nullptr) : QAbstractItemView(parent) {}
    QHeaderView* header() { return &hdr; }
    void expandAll() {}
    void collapseAll() {}
    void expand(const QModelIndex&) {}
    void collapse(const QModelIndex&) {}
    void setHeaderHidden(bool) {}
    void resizeColumnToContents(int) {}
    bool isExpanded(const QModelIndex&) const { return false; }
};

class QTableView : public QAbstractItemView {
public:
    QHeaderView hor_hdr;
    QHeaderView vert_hdr;
    QTableView(QWidget* parent = nullptr) : QAbstractItemView(parent) {}
    QHeaderView* horizontalHeader() { return &hor_hdr; }
    QHeaderView* verticalHeader() { return &vert_hdr; }
    void setWordWrap(bool) {}
};

class QListWidget : public QListView {
public:
    QListWidget(QWidget* parent = nullptr) : QListView(parent) {}
    void addItem(const QString&) {}
    void clear() {}
    int count() const { return 0; }
};

class QLineEdit : public QWidget {
public:
    enum EchoMode { Normal, NoEcho, Password, PasswordEchoOnEdit };
    std::function<void(const QString&)> textEdited;
    std::function<void(const QString&)> textChanged;
    QString txt;
    QLineEdit(QWidget* parent = nullptr) : QWidget(parent) {}
    QLineEdit(const QString& s, QWidget* parent = nullptr) : QWidget(parent), txt(s) {}
    void setEchoMode(EchoMode) {}
    QString text() const { return txt; }
    void setText(const QString& s) {
        txt = s;
        if (textChanged) textChanged(txt);
    }
    void selectAll() {}
    void clear() { txt.clear(); }
    void setPlaceholderText(const QString&) {}
    bool hasSelectedText() const { return false; }
    int cursorPosition() const { return static_cast<int>(txt.size()); }
    void setCursorPosition(int) {}
    void cursorWordBackward(bool = false) {}
    void cursorWordForward(bool = false) {}
    void end(bool = false) {}
    void home(bool = false) {}
    void del() {}
    void cursorForward(bool = false, int = 1) {}
    void cursorBackward(bool = false, int = 1) {}
};

class QTextEdit : public QWidget {
public:
    QString txt;
    QTextEdit(QWidget* parent = nullptr) : QWidget(parent) {}
    QString toPlainText() const { return txt; }
    void setPlainText(const QString& s) { txt = s; }
    void setText(const QString& s) { txt = s; }
    void setHtml(const QString& html) { txt = html; }
    void setReadOnly(bool) {}
    void clear() { txt.clear(); }
};

class QLabel : public QWidget {
public:
    QString txt;
    QLabel(QWidget* parent = nullptr) : QWidget(parent) {}
    QLabel(const QString& text, QWidget* parent = nullptr) : QWidget(parent), txt(text) {}
    void setText(const QString& text) { txt = text; }
    QString text() const { return txt; }
    void clear() { txt.clear(); }
    void setMaximumWidth(int) {}
    void adjustSize() {}
    void setPixmap(const RawPixmap&) {}
    void setAlignment(int) {}
    void setWordWrap(bool) {}
    void setMargin(int) {}
};

class QPushButton : public QWidget {
public:
    QString txt;
    QPushButton(QWidget* parent = nullptr) : QWidget(parent) {}
    QPushButton(const QString& text, QWidget* parent = nullptr) : QWidget(parent), txt(text) {}
    void setText(const QString& text) { txt = text; }
    QString text() const { return txt; }
};

class QCheckBox : public QWidget {
public:
    bool checked = false;
    QCheckBox(QWidget* parent = nullptr) : QWidget(parent) {}
    QCheckBox(const QString&, QWidget* parent = nullptr) : QWidget(parent) {}
    bool isChecked() const { return checked; }
    void setChecked(bool c) { checked = c; }
};

class QSlider : public QWidget {
public:
    int val = 0;
    QSlider(QWidget* parent = nullptr) : QWidget(parent) {}
    QSlider(int = 0, QWidget* parent = nullptr) : QWidget(parent) {}
    int value() const { return val; }
    void setValue(int v) { val = v; }
    void setRange(int, int) {}
    void setSingleStep(int) {}
};

class QScrollBar : public QWidget {
public:
    int val = 0;
    int minimum_val = 0;
    int maximum_val = 100;
    static inline void* actionTriggered = nullptr;
    QScrollBar(QWidget* parent = nullptr) : QWidget(parent) {}
    int value() const { return val; }
    void setValue(int v) { val = v; }
    void setRange(int mn, int mx) { minimum_val = mn; maximum_val = mx; }
    void setMinimum(int v) { minimum_val = v; }
    void setMaximum(int v) { maximum_val = v; }
    int maximum() const { return maximum_val; }
    int minimum() const { return minimum_val; }
    void setSingleStep(int) {}
    void setPageStep(int) {}
};

class QLayout : public QWidget {
public:
    void addWidget(QWidget*, int = 0, int = 0) {}
    void removeWidget(QWidget*) {}
    void setContentsMargins(int, int, int, int) {}
    void setSpacing(int) {}
};

class QBoxLayout : public QLayout {
public:
    enum Direction { LeftToRight, RightToLeft, TopToBottom, BottomToTop };
    QBoxLayout(Direction, QWidget* parent = nullptr) {}
    void addLayout(QLayout*) {}
    void addStretch(int = 0) {}
    void addWidget(QWidget*, int = 0, int = 0) {}
};

class QVBoxLayout : public QBoxLayout {
public:
    QVBoxLayout(QWidget* parent = nullptr) : QBoxLayout(TopToBottom, parent) {}
};

class QHBoxLayout : public QBoxLayout {
public:
    QHBoxLayout(QWidget* parent = nullptr) : QBoxLayout(LeftToRight, parent) {}
};

class QStackedWidget : public QWidget {
public:
    QStackedWidget(QWidget* parent = nullptr) : QWidget(parent) {}
    int addWidget(QWidget*) { return 0; }
    void setCurrentIndex(int) {}
    void setCurrentWidget(QWidget*) {}
    int currentIndex() const { return 0; }
};

class QScroller {
public:
    enum ScrollerGestureType { TouchGesture, LeftMouseButtonGesture, RightMouseButtonGesture, MiddleMouseButtonGesture };
    static void grabGesture(QWidget*, int = 0) {}
};

class QSizePolicy {
public:
    enum Policy { Fixed, Minimum, Maximum, Preferred, Expanding, MinimumExpanding, Ignored };
    QSizePolicy() = default;
    QSizePolicy(Policy, Policy) {}
};

class QPalette {
public:
    enum ColorRole { Window, WindowText, Base, AlternateBase, ToolTipBase, ToolTipText, Text, Button, ButtonText, BrightText, Highlight, HighlightedText };
    QColor color(ColorRole) const { return QColor(); }
    void setColor(ColorRole, const QColor&) {}
};

class QFileSystemModel : public QAbstractItemModel {
public:
    QFileSystemModel(QWidget* parent = nullptr) {}
    QModelIndex setRootPath(const QString&) { return QModelIndex(); }
    QString filePath(const QModelIndex&) const { return QString(); }
};

class QColorDialog : public QWidget {
public:
    enum ColorDialogOption { ShowAlphaChannel = 0x00000001, NoButtons = 0x00000002, DontUseNativeDialog = 0x00000004 };
    static inline void* colorSelected = nullptr;
    static inline void* finished = nullptr;
    QColorDialog(QWidget* parent = nullptr) : QWidget(parent) {}
    void setOption(ColorDialogOption, bool = true) {}
    static QColor getColor(const QColor& initial = QColor(), QWidget* parent = nullptr, const QString& title = QString()) {
        return initial;
    }
};

class QFileDialog : public QWidget {
public:
    QString dialog_title;
    QString dialog_dir;
    QString dialog_filter;
    QStringList selected;

    static std::string shell_quote(const std::string& s) {
        std::string out = "'";
        for (char c : s) {
            if (c == '\'') out += "'\\''";
            else out.push_back(c);
        }
        out.push_back('\'');
        return out;
    }
    static std::string run_dialog_cmd(const std::string& cmd) {
        FILE* fp = ::popen(cmd.c_str(), "r");
        if (!fp) return "";
        std::string res;
        char buf[512];
        while (std::fgets(buf, sizeof(buf), fp)) res += buf;
        int rc = ::pclose(fp);
        if (rc != 0) return "";
        while (!res.empty() && (res.back() == '\n' || res.back() == '\r')) res.pop_back();
        return res;
    }
    static bool has_tool(const char* name) {
        std::string cmd = std::string("command -v ") + name + " >/dev/null 2>&1";
        return std::system(cmd.c_str()) == 0;
    }

    QFileDialog(QWidget* parent = nullptr, const QString& title = "", const QString& dir = "", const QString& filter = "")
        : QWidget(parent), dialog_title(title), dialog_dir(dir), dialog_filter(filter) {}
    void setDirectory(const QString& dir) { dialog_dir = dir; }
    bool exec() {
        selected.clear();
        QString res = getOpenFileName(this, dialog_title, dialog_dir, dialog_filter);
        if (!res.isEmpty()) {
            selected.push_back(res);
            return true;
        }
        return false;
    }
    QStringList selectedFiles() const { return selected; }
    static QString getExistingDirectory(QWidget* = nullptr, const QString& title = "", const QString& dir = "") {
        std::string t = title.isEmpty() ? "Select Folder" : title.toStdString();
        std::string d = dir.toStdString();
        if (has_tool("zenity")) {
            std::string cmd = "zenity --file-selection --directory --title=" + shell_quote(t);
            if (!d.empty()) cmd += " --filename=" + shell_quote(d + "/");
            cmd += " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        if (has_tool("kdialog")) {
            std::string cmd = "kdialog --getexistingdirectory " + shell_quote(d.empty() ? "." : d) + " --title " + shell_quote(t) + " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        return QString();
    }
    static QString getOpenFileName(QWidget* = nullptr, const QString& title = "", const QString& dir = "", const QString& = "") {
        std::string t = title.isEmpty() ? "Open File" : title.toStdString();
        std::string d = dir.toStdString();
        if (has_tool("zenity")) {
            std::string cmd = "zenity --file-selection --title=" + shell_quote(t);
            if (!d.empty()) cmd += " --filename=" + shell_quote(d + "/");
            cmd += " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        if (has_tool("kdialog")) {
            std::string cmd = "kdialog --getopenfilename " + shell_quote(d.empty() ? "." : d) + " --title " + shell_quote(t) + " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        return QString();
    }
    static QString getSaveFileName(QWidget* = nullptr, const QString& title = "", const QString& dir = "", const QString& = "") {
        std::string t = title.isEmpty() ? "Save File" : title.toStdString();
        std::string d = dir.toStdString();
        if (has_tool("zenity")) {
            std::string cmd = "zenity --file-selection --save --confirm-overwrite --title=" + shell_quote(t);
            if (!d.empty()) cmd += " --filename=" + shell_quote(d + "/");
            cmd += " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        if (has_tool("kdialog")) {
            std::string cmd = "kdialog --getsavefilename " + shell_quote(d.empty() ? "." : d) + " --title " + shell_quote(t) + " 2>/dev/null";
            return QString::fromStdString(run_dialog_cmd(cmd));
        }
        return QString();
    }
};

class QQuickWidget : public QWidget {
public:
    QQuickWidget(QWidget* parent = nullptr) : QWidget(parent) {}
};

class TouchTextEdit : public QWidget {
public:
    static inline void* confirmed = nullptr;
    static inline void* cancelled = nullptr;
    QString text() const { return QString(); }
    void setText(const QString&) {}
    template<typename... Args>
    TouchTextEdit(Args&&...) {}
    template<typename... Args>
    void set_text(Args&&...) {}
};

class TouchSlider : public QWidget {
public:
    static inline void* itemSelected = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchSlider(Args&&...) {}
};
class TouchConfigMenu : public QWidget { public: template<typename... Args> TouchConfigMenu(Args&&...) {} };

class TouchCheckbox : public QWidget {
public:
    static inline void* itemSelected = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchCheckbox(Args&&...) {}
};

class TouchListView : public QWidget {
public:
    QSortFilterProxyModel* proxy_model = nullptr;
    static inline void* itemSelected = nullptr;
    static inline void* itemDeleted = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args>
    TouchListView(Args&&...) {
        proxy_model = new QSortFilterProxyModel();
    }
    void update_model() {}
};

class TouchCopyOptions : public QWidget {
public:
    static inline void* copyClicked = nullptr;
    static inline void* searchClicked = nullptr;
    static inline void* scholarClicked = nullptr;
    static inline void* googleClicked = nullptr;
    static inline void* highlightClicked = nullptr;
    static inline void* downloadClicked = nullptr;
    static inline void* smartJumpClicked = nullptr;
    template<typename... Args> TouchCopyOptions(Args&&...) {}
};

class TouchRectangleSelectUI : public QWidget {
public:
    static inline void* rectangleSelected = nullptr;
    template<typename... Args> TouchRectangleSelectUI(Args&&...) {}
};

class TouchRangeSelectUI : public QWidget {
public:
    static inline void* rangeSelected = nullptr;
    static inline void* rangeCanceled = nullptr;
    template<typename... Args> TouchRangeSelectUI(Args&&...) {}
};

class TouchPageSelector : public QWidget {
public:
    static inline void* pageSelected = nullptr;
    template<typename... Args> TouchPageSelector(Args&&...) {}
};

class TouchMainMenu : public QWidget {
public:
    static inline void* fullscreenClicked = nullptr;
    static inline void* selectTextClicked = nullptr;
    static inline void* openNewDocClicked = nullptr;
    static inline void* openPrevDocClicked = nullptr;
    static inline void* highlightsClicked = nullptr;
    static inline void* tocClicked = nullptr;
    static inline void* bookmarksClicked = nullptr;
    static inline void* hintClicked = nullptr;
    static inline void* commandsClicked = nullptr;
    static inline void* drawingModeClicked = nullptr;
    static inline void* settingsClicked = nullptr;
    static inline void* rulerModeClicked = nullptr;
    static inline void* searchClicked = nullptr;
    static inline void* addBookmarkClicked = nullptr;
    static inline void* portalClicked = nullptr;
    static inline void* deletePortalClicked = nullptr;
    static inline void* globalBookmarksClicked = nullptr;
    static inline void* globalHighlightsClicked = nullptr;
    static inline void* ttsClicked = nullptr;
    static inline void* horizontalLockClicked = nullptr;
    static inline void* darkColorschemeClicked = nullptr;
    static inline void* lightColorschemeClicked = nullptr;
    static inline void* customColorschemeClicked = nullptr;
    static inline void* downloadPaperClicked = nullptr;
    static inline void* fitToPageWidthClicked = nullptr;
    static inline void* gotoPageClicked = nullptr;
    template<typename... Args> TouchMainMenu(Args&&...) {}
};

class TouchSearchButtons : public QWidget {
public:
    static inline void* nextPressed = nullptr;
    static inline void* previousPressed = nullptr;
    static inline void* initialPressed = nullptr;
    template<typename... Args> TouchSearchButtons(Args&&...) {}
};

class TouchDeleteButton : public QWidget { public: template<typename... Args> TouchDeleteButton(Args&&...) {} };

class TouchHighlightButtons : public QWidget {
public:
    TouchHighlightButtons* highlight_buttons = this;
    static inline void* deletePressed = nullptr;
    static inline void* editPressed = nullptr;
    static inline void* changeColorPressed = nullptr;
    template<typename... Args>
    TouchHighlightButtons(Args&&...) {}
    void setHighlightType(char) {}
    void setHighlightType(int) {}
};

class TouchAudioButtons : public QWidget {
public:
    static inline void* playPressed = nullptr;
    static inline void* stopPressed = nullptr;
    static inline void* pausePressed = nullptr;
    static inline void* rateChanged = nullptr;
    void set_rate(float) {}
    void set_rate(double) {}
    void set_playing() {}
    void set_paused(bool = true) {}
    template<typename... Args>
    TouchAudioButtons(Args&&...) {}
};

class TouchDrawControls : public QWidget {
public:
    TouchDrawControls* controls_ui = this;
    static inline void* exitDrawModePressed = nullptr;
    static inline void* changeColorPressed = nullptr;
    static inline void* enablePenDrawModePressed = nullptr;
    static inline void* screenshotPressed = nullptr;
    static inline void* saveScratchpadPressed = nullptr;
    static inline void* loadScratchpadPressed = nullptr;
    static inline void* movePressed = nullptr;
    static inline void* toggleScratchpadPressed = nullptr;
    static inline void* disablePenDrawModePressed = nullptr;
    static inline void* eraserPressed = nullptr;
    static inline void* penSizeChanged = nullptr;
    template<typename... Args>
    TouchDrawControls(Args&&...) {}
    void set_scratchpad_mode(bool) {}
    void set_pen_size(float) {}
};

class TouchMacroEditor : public QWidget {
public:
    static inline void* macroConfirmed = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchMacroEditor(Args&&...) {}
};

class TouchGenericButtons : public QWidget {
public:
    static inline void* buttonPressed = nullptr;
    template<typename... Args>
    TouchGenericButtons(Args&&...) {}
};

class TouchMarkSelector : public QWidget {
public:
    static inline void* onMarkSelected = nullptr;
    template<typename... Args> TouchMarkSelector(Args&&...) {}
};

class TouchSettings : public QWidget { public: template<typename... Args> TouchSettings(Args&&...) {} };

inline QWidget* focusWidget() { return nullptr; }

void split_root_file(std::string path, std::string& out_root, std::string& out_partial);

inline void split_root_file(const QString& path, QString& out_root, QString& out_partial) {
    std::string r, p;
    ::split_root_file(path.toStdString(), r, p);
    out_root = QString::fromStdString(r);
    out_partial = QString::fromStdString(p);
}

class NullTextToSpeechHandler;
using QtTextToSpeechHandler = NullTextToSpeechHandler;
