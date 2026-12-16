// Minimal ordered JSON DOM (parse + serialize) for game data and save files. No dependencies.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace mesa {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(std::nullptr_t) {}
    Json(bool b) : type_(Type::Bool), b_(b) {}
    Json(int v) : type_(Type::Number), n_(v) {}
    Json(int64_t v) : type_(Type::Number), n_(static_cast<double>(v)) {}
    Json(double v) : type_(Type::Number), n_(v) {}
    Json(float v) : type_(Type::Number), n_(v) {}
    Json(const char* s) : type_(Type::String), s_(s) {}
    Json(std::string s) : type_(Type::String), s_(std::move(s)) {}

    static Json array() { Json j; j.type_ = Type::Array; return j; }
    static Json object() { Json j; j.type_ = Type::Object; return j; }
    static Json parse(const std::string& text, std::string* err = nullptr);
    static Json load_file(const std::string& path, std::string* err = nullptr);
    std::string dump(int indent = -1) const;
    bool save_file(const std::string& path, int indent = 1) const;

    Type type() const { return type_; }
    bool is_null() const { return type_ == Type::Null; }
    bool is_bool() const { return type_ == Type::Bool; }
    bool is_number() const { return type_ == Type::Number; }
    bool is_string() const { return type_ == Type::String; }
    bool is_array() const { return type_ == Type::Array; }
    bool is_object() const { return type_ == Type::Object; }

    // Lenient accessors: return the fallback on type mismatch.
    double num(double fb = 0.0) const { return type_ == Type::Number ? n_ : (type_ == Type::Bool ? (b_ ? 1.0 : 0.0) : fb); }
    float f(float fb = 0.f) const { return static_cast<float>(num(fb)); }
    int i(int fb = 0) const { return type_ == Type::Number ? static_cast<int>(n_) : (type_ == Type::Bool ? (b_ ? 1 : 0) : fb); }
    int64_t i64(int64_t fb = 0) const { return type_ == Type::Number ? static_cast<int64_t>(n_) : fb; }
    bool b(bool fb = false) const { return type_ == Type::Bool ? b_ : (type_ == Type::Number ? n_ != 0.0 : fb); }
    const std::string& s() const { static const std::string empty; return type_ == Type::String ? s_ : empty; }
    std::string str(const std::string& fb) const { return type_ == Type::String ? s_ : fb; }

    size_t size() const;
    const Json& operator[](size_t idx) const;
    const Json& operator[](int idx) const { return (*this)[static_cast<size_t>(idx < 0 ? 0 : idx)]; }
    const Json& operator[](const std::string& key) const;
    const Json& operator[](const char* key) const { return (*this)[std::string(key)]; }
    bool has(const std::string& key) const;
    const Json* find(const std::string& key) const;

    // Mutation
    Json& set(const std::string& key, Json v);
    Json& push(Json v);
    Json& at_mut(const std::string& key);  // creates when missing (object only)

    const std::vector<Json>& items() const { return arr_; }
    std::vector<Json>& items_mut() { return arr_; }
    const std::vector<std::pair<std::string, Json>>& entries() const { return obj_; }

    // helpers
    float get_f(const std::string& key, float fb = 0.f) const { return (*this)[key].f(fb); }
    int get_i(const std::string& key, int fb = 0) const { return (*this)[key].i(fb); }
    bool get_b(const std::string& key, bool fb = false) const { return (*this)[key].b(fb); }
    std::string get_s(const std::string& key, const std::string& fb = "") const { return (*this)[key].str(fb); }

private:
    void dump_to(std::string& out, int indent, int depth) const;
    void reindex() const;
    Type type_ = Type::Null;
    bool b_ = false;
    double n_ = 0.0;
    std::string s_;
    std::vector<Json> arr_;
    std::vector<std::pair<std::string, Json>> obj_;
    mutable std::shared_ptr<std::map<std::string, size_t>> index_;
    friend class JsonParser;
};

std::string read_text_file(const std::string& path, bool* ok = nullptr);
bool write_text_file(const std::string& path, const std::string& text);

}  // namespace mesa
