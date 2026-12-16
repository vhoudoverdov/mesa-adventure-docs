#include "json.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace mesa {

namespace {
const Json& null_json() {
    static const Json n;
    return n;
}
}  // namespace

class JsonParser {
public:
    JsonParser(const std::string& t) : s(t.data()), e(t.data() + t.size()), p(t.data()) {}
    Json parse_root(std::string* err) {
        Json v = value();
        ws();
        if (!ok || p != e) {
            if (err) *err = "json parse error at offset " + std::to_string(p - s);
            return Json();
        }
        return v;
    }

private:
    const char* s;
    const char* e;
    const char* p;
    bool ok = true;

    void ws() {
        while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p;
    }
    Json fail() {
        ok = false;
        return Json();
    }
    Json value() {
        ws();
        if (p >= e) return fail();
        char c = *p;
        if (c == '{') return object();
        if (c == '[') return array();
        if (c == '"') return Json(string());
        if (c == 't' && e - p >= 4 && !std::strncmp(p, "true", 4)) { p += 4; return Json(true); }
        if (c == 'f' && e - p >= 5 && !std::strncmp(p, "false", 5)) { p += 5; return Json(false); }
        if (c == 'n' && e - p >= 4 && !std::strncmp(p, "null", 4)) { p += 4; return Json(); }
        if (c == 'N' && e - p >= 3 && !std::strncmp(p, "NaN", 3)) { p += 3; return Json(); }
        if (c == 'I' && e - p >= 8 && !std::strncmp(p, "Infinity", 8)) { p += 8; return Json(1e300); }
        if (c == '-' || (c >= '0' && c <= '9')) return number();
        return fail();
    }
    Json number() {
        char* end = nullptr;
        double v = std::strtod(p, &end);
        if (end == p) return fail();
        p = end;
        return Json(v);
    }
    static void utf8(std::string& out, unsigned cp) {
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
    unsigned hex4() {
        unsigned v = 0;
        for (int k = 0; k < 4 && p < e; ++k, ++p) {
            char c = *p;
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
        }
        return v;
    }
    std::string string() {
        std::string out;
        ++p;  // opening quote
        while (p < e && *p != '"') {
            char c = *p++;
            if (c != '\\') { out += c; continue; }
            if (p >= e) break;
            char esc = *p++;
            switch (esc) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    unsigned cp = hex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF && p + 1 < e && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        unsigned lo = hex4();
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    utf8(out, cp);
                    break;
                }
                default: out += esc;
            }
        }
        if (p < e) ++p;
        else ok = false;
        return out;
    }
    Json array() {
        Json j = Json::array();
        ++p;
        ws();
        if (p < e && *p == ']') { ++p; return j; }
        while (ok) {
            j.arr_.push_back(value());
            ws();
            if (p < e && *p == ',') { ++p; continue; }
            if (p < e && *p == ']') { ++p; break; }
            return fail();
        }
        return j;
    }
    Json object() {
        Json j = Json::object();
        ++p;
        ws();
        if (p < e && *p == '}') { ++p; return j; }
        while (ok) {
            ws();
            if (p >= e || *p != '"') return fail();
            std::string k = string();
            ws();
            if (p >= e || *p != ':') return fail();
            ++p;
            Json v = value();
            j.obj_.emplace_back(std::move(k), std::move(v));
            ws();
            if (p < e && *p == ',') { ++p; continue; }
            if (p < e && *p == '}') { ++p; break; }
            return fail();
        }
        return j;
    }
};

Json Json::parse(const std::string& text, std::string* err) {
    JsonParser ps(text);
    return ps.parse_root(err);
}

std::string read_text_file(const std::string& path, bool* ok) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (ok) *ok = false;
        return {};
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (ok) *ok = true;
    return ss.str();
}

bool write_text_file(const std::string& path, const std::string& text) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << text;
    return static_cast<bool>(f);
}

Json Json::load_file(const std::string& path, std::string* err) {
    bool ok = false;
    std::string t = read_text_file(path, &ok);
    if (!ok) {
        if (err) *err = "cannot open " + path;
        return Json();
    }
    return parse(t, err);
}

bool Json::save_file(const std::string& path, int indent) const { return write_text_file(path, dump(indent)); }

size_t Json::size() const {
    if (type_ == Type::Array) return arr_.size();
    if (type_ == Type::Object) return obj_.size();
    return 0;
}

const Json& Json::operator[](size_t idx) const {
    if (type_ == Type::Array && idx < arr_.size()) return arr_[idx];
    return null_json();
}

void Json::reindex() const {
    index_ = std::make_shared<std::map<std::string, size_t>>();
    for (size_t k = 0; k < obj_.size(); ++k) (*index_)[obj_[k].first] = k;
}

const Json* Json::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    if (obj_.size() > 12) {
        if (!index_ || index_->size() != obj_.size()) reindex();
        auto it = index_->find(key);
        return it == index_->end() ? nullptr : &obj_[it->second].second;
    }
    for (const auto& kv : obj_)
        if (kv.first == key) return &kv.second;
    return nullptr;
}

const Json& Json::operator[](const std::string& key) const {
    const Json* f = find(key);
    return f ? *f : null_json();
}

bool Json::has(const std::string& key) const { return find(key) != nullptr; }

Json& Json::set(const std::string& key, Json v) {
    if (type_ != Type::Object) { *this = object(); }
    for (auto& kv : obj_)
        if (kv.first == key) { kv.second = std::move(v); return kv.second; }
    obj_.emplace_back(key, std::move(v));
    index_.reset();
    return obj_.back().second;
}

Json& Json::at_mut(const std::string& key) {
    if (type_ != Type::Object) { *this = object(); }
    for (auto& kv : obj_)
        if (kv.first == key) return kv.second;
    obj_.emplace_back(key, Json());
    index_.reset();
    return obj_.back().second;
}

Json& Json::push(Json v) {
    if (type_ != Type::Array) { *this = array(); }
    arr_.push_back(std::move(v));
    return arr_.back();
}

static void dump_string(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

void Json::dump_to(std::string& out, int indent, int depth) const {
    auto nl = [&](int d) {
        if (indent < 0) return;
        out += '\n';
        out.append(static_cast<size_t>(d * indent), ' ');
    };
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += b_ ? "true" : "false"; break;
        case Type::Number: {
            if (!std::isfinite(n_)) { out += "null"; break; }
            char buf[40];
            if (n_ == std::floor(n_) && std::fabs(n_) < 1e15) std::snprintf(buf, sizeof buf, "%.0f", n_);
            else std::snprintf(buf, sizeof buf, "%.17g", n_);
            out += buf;
            break;
        }
        case Type::String: dump_string(out, s_); break;
        case Type::Array:
            out += '[';
            for (size_t k = 0; k < arr_.size(); ++k) {
                if (k) out += ',';
                nl(depth + 1);
                arr_[k].dump_to(out, indent, depth + 1);
            }
            if (!arr_.empty()) nl(depth);
            out += ']';
            break;
        case Type::Object:
            out += '{';
            for (size_t k = 0; k < obj_.size(); ++k) {
                if (k) out += ',';
                nl(depth + 1);
                dump_string(out, obj_[k].first);
                out += indent >= 0 ? ": " : ":";
                obj_[k].second.dump_to(out, indent, depth + 1);
            }
            if (!obj_.empty()) nl(depth);
            out += '}';
            break;
    }
}

std::string Json::dump(int indent) const {
    std::string out;
    dump_to(out, indent, 0);
    return out;
}

}  // namespace mesa
