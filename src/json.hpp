// Petit parseur / sérialiseur JSON autonome (UTF-8).
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace json {

class Value;
using Array = std::vector<Value>;
// Objet : conserve l'ordre d'insertion (utile pour des fichiers lisibles).
using Object = std::vector<std::pair<std::string, Value>>;

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool b) : type_(Type::Bool), b_(b) {}
    Value(int n) : type_(Type::Number), n_(n) {}
    Value(int64_t n) : type_(Type::Number), n_(static_cast<double>(n)) {}
    Value(double n) : type_(Type::Number), n_(n) {}
    Value(const char* s) : type_(Type::String), s_(std::make_shared<std::string>(s)) {}
    Value(std::string s) : type_(Type::String), s_(std::make_shared<std::string>(std::move(s))) {}
    Value(Array a) : type_(Type::Array), a_(std::make_shared<Array>(std::move(a))) {}
    Value(Object o) : type_(Type::Object), o_(std::make_shared<Object>(std::move(o))) {}

    static Value array() { return Value(Array{}); }
    static Value object() { return Value(Object{}); }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool(bool def = false) const { return type_ == Type::Bool ? b_ : def; }
    double asNumber(double def = 0) const { return type_ == Type::Number ? n_ : def; }
    int64_t asInt(int64_t def = 0) const { return type_ == Type::Number ? static_cast<int64_t>(n_) : def; }
    std::string asString(const std::string& def = "") const { return type_ == Type::String ? *s_ : def; }

    const Array& items() const { static const Array empty; return type_ == Type::Array ? *a_ : empty; }
    Array& items() { if (type_ != Type::Array) *this = Value(Array{}); detach(); return *a_; }
    const Object& members() const { static const Object empty; return type_ == Type::Object ? *o_ : empty; }

    size_t size() const {
        if (type_ == Type::Array) return a_->size();
        if (type_ == Type::Object) return o_->size();
        return 0;
    }

    // Accès en lecture : renvoie Null si absent.
    const Value& operator[](const std::string& key) const {
        static const Value null;
        if (type_ != Type::Object) return null;
        for (auto& kv : *o_) if (kv.first == key) return kv.second;
        return null;
    }
    const Value& operator[](const char* key) const { return (*this)[std::string(key)]; }
    const Value& operator[](size_t i) const {
        static const Value null;
        if (type_ != Type::Array || i >= a_->size()) return null;
        return (*a_)[i];
    }
    const Value& operator[](int i) const { return (*this)[static_cast<size_t>(i < 0 ? 0 : i)]; }
    bool has(const std::string& key) const {
        if (type_ != Type::Object) return false;
        for (auto& kv : *o_) if (kv.first == key) return true;
        return false;
    }

    // Écriture.
    Value& set(const std::string& key, Value v) {
        if (type_ != Type::Object) *this = Value(Object{});
        detach();
        for (auto& kv : *o_) if (kv.first == key) { kv.second = std::move(v); return *this; }
        o_->emplace_back(key, std::move(v));
        return *this;
    }
    Value& push(Value v) {
        if (type_ != Type::Array) *this = Value(Array{});
        detach();
        a_->push_back(std::move(v));
        return *this;
    }
    // Accès mutable à un membre (créé si absent).
    Value& at(const std::string& key) {
        if (type_ != Type::Object) *this = Value(Object{});
        detach();
        for (auto& kv : *o_) if (kv.first == key) return kv.second;
        o_->emplace_back(key, Value());
        return o_->back().second;
    }
    Value& at(size_t i) { detach(); return (*a_)[i]; }
    void erase(const std::string& key) {
        if (type_ != Type::Object) return;
        detach();
        for (auto it = o_->begin(); it != o_->end(); ++it)
            if (it->first == key) { o_->erase(it); return; }
    }

    std::string dump(bool pretty = false) const { std::string out; write(out, pretty, 0); return out; }

    // Copie profonde (les conteneurs sont partagés en copy-on-write).
    void detach() {
        if (type_ == Type::Array && a_.use_count() > 1) a_ = std::make_shared<Array>(*a_);
        if (type_ == Type::Object && o_.use_count() > 1) o_ = std::make_shared<Object>(*o_);
        if (type_ == Type::String && s_.use_count() > 1) s_ = std::make_shared<std::string>(*s_);
    }

private:
    void write(std::string& out, bool pretty, int depth) const;

    Type type_ = Type::Null;
    bool b_ = false;
    double n_ = 0;
    std::shared_ptr<std::string> s_;
    std::shared_ptr<Array> a_;
    std::shared_ptr<Object> o_;
};

inline void escapeString(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                snprintf(buf, sizeof buf, "\\u%04x", c);
                out += buf;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    out += '"';
}

inline void Value::write(std::string& out, bool pretty, int depth) const {
    auto nl = [&](int d) {
        if (!pretty) return;
        out += '\n';
        out.append(static_cast<size_t>(d) * 2, ' ');
    };
    switch (type_) {
    case Type::Null: out += "null"; break;
    case Type::Bool: out += b_ ? "true" : "false"; break;
    case Type::Number: {
        if (n_ == static_cast<double>(static_cast<int64_t>(n_)) && n_ < 9e15 && n_ > -9e15) {
            out += std::to_string(static_cast<int64_t>(n_));
        } else {
            char buf[32];
            snprintf(buf, sizeof buf, "%.17g", n_);
            out += buf;
        }
        break;
    }
    case Type::String: escapeString(out, *s_); break;
    case Type::Array: {
        out += '[';
        bool first = true;
        for (auto& v : *a_) {
            if (!first) out += ',';
            first = false;
            nl(depth + 1);
            v.write(out, pretty, depth + 1);
        }
        if (!a_->empty()) nl(depth);
        out += ']';
        break;
    }
    case Type::Object: {
        out += '{';
        bool first = true;
        for (auto& kv : *o_) {
            if (!first) out += ',';
            first = false;
            nl(depth + 1);
            escapeString(out, kv.first);
            out += pretty ? ": " : ":";
            kv.second.write(out, pretty, depth + 1);
        }
        if (!o_->empty()) nl(depth);
        out += '}';
        break;
    }
    }
}

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}

    Value parse() {
        ws();
        Value v = value(0);
        ws();
        if (i_ != s_.size()) fail("caractères en trop");
        return v;
    }

private:
    [[noreturn]] void fail(const char* msg) {
        throw std::runtime_error(std::string("JSON invalide (") + msg + ") à la position " + std::to_string(i_));
    }
    void ws() { while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\n' || s_[i_] == '\r' || s_[i_] == '\t')) ++i_; }
    bool lit(const char* w) {
        size_t n = strlen(w);
        if (s_.compare(i_, n, w) == 0) { i_ += n; return true; }
        return false;
    }

    Value value(int depth) {
        if (depth > 256) fail("imbrication trop profonde");
        if (i_ >= s_.size()) fail("fin inattendue");
        char c = s_[i_];
        if (c == '{') return object(depth);
        if (c == '[') return arr(depth);
        if (c == '"') return Value(str());
        if (lit("true")) return Value(true);
        if (lit("false")) return Value(false);
        if (lit("null")) return Value();
        if (c == '-' || (c >= '0' && c <= '9')) return number();
        fail("valeur attendue");
    }

    Value number() {
        size_t start = i_;
        if (s_[i_] == '-') ++i_;
        while (i_ < s_.size() && (isdigit(static_cast<unsigned char>(s_[i_])) || s_[i_] == '.' || s_[i_] == 'e' ||
                                  s_[i_] == 'E' || s_[i_] == '+' || s_[i_] == '-'))
            ++i_;
        return Value(strtod(s_.c_str() + start, nullptr));
    }

    static void putUtf8(std::string& out, uint32_t cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    uint32_t hex4() {
        if (i_ + 4 > s_.size()) fail("\\u incomplet");
        uint32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            char h = s_[i_++];
            v <<= 4;
            if (h >= '0' && h <= '9') v |= h - '0';
            else if (h >= 'a' && h <= 'f') v |= h - 'a' + 10;
            else if (h >= 'A' && h <= 'F') v |= h - 'A' + 10;
            else fail("hex invalide");
        }
        return v;
    }

    std::string str() {
        ++i_;  // "
        std::string out;
        while (true) {
            if (i_ >= s_.size()) fail("chaîne non terminée");
            char c = s_[i_++];
            if (c == '"') break;
            if (c != '\\') { out += c; continue; }
            if (i_ >= s_.size()) fail("échappement incomplet");
            char e = s_[i_++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                uint32_t cp = hex4();
                if (cp >= 0xD800 && cp <= 0xDBFF && i_ + 6 <= s_.size() && s_[i_] == '\\' && s_[i_ + 1] == 'u') {
                    i_ += 2;
                    uint32_t lo = hex4();
                    if (lo >= 0xDC00 && lo <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    else { putUtf8(out, 0xFFFD); cp = lo; }
                } else if (cp >= 0xD800 && cp <= 0xDFFF) {
                    cp = 0xFFFD;
                }
                putUtf8(out, cp);
                break;
            }
            default: fail("échappement inconnu");
            }
        }
        return out;
    }

    Value arr(int depth) {
        ++i_;
        Value v = Value::array();
        ws();
        if (i_ < s_.size() && s_[i_] == ']') { ++i_; return v; }
        while (true) {
            ws();
            v.push(value(depth + 1));
            ws();
            if (i_ >= s_.size()) fail("tableau non terminé");
            if (s_[i_] == ',') { ++i_; continue; }
            if (s_[i_] == ']') { ++i_; break; }
            fail("',' ou ']' attendu");
        }
        return v;
    }

    Value object(int depth) {
        ++i_;
        Value v = Value::object();
        ws();
        if (i_ < s_.size() && s_[i_] == '}') { ++i_; return v; }
        while (true) {
            ws();
            if (i_ >= s_.size() || s_[i_] != '"') fail("clé attendue");
            std::string k = str();
            ws();
            if (i_ >= s_.size() || s_[i_] != ':') fail("':' attendu");
            ++i_;
            ws();
            v.set(k, value(depth + 1));
            ws();
            if (i_ >= s_.size()) fail("objet non terminé");
            if (s_[i_] == ',') { ++i_; continue; }
            if (s_[i_] == '}') { ++i_; break; }
            fail("',' ou '}' attendu");
        }
        return v;
    }

    const std::string& s_;
    size_t i_ = 0;
};

inline Value parse(const std::string& s) { return Parser(s).parse(); }

// Variante sans exception : renvoie false si le texte n'est pas du JSON valide.
inline bool tryParse(const std::string& s, Value& out) {
    try { out = parse(s); return true; } catch (...) { return false; }
}

}  // namespace json
