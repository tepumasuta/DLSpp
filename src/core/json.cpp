#include "dls/json.hpp"

#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace dls {
namespace {

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    Json parse_document() {
        skip_ws();
        Json result = parse_value();
        skip_ws();
        if (pos_ != text_.size()) fail("unexpected trailing data");
        return result;
    }

private:
    std::string_view text_;
    std::size_t pos_{};

    [[noreturn]] void fail(std::string_view message) const {
        throw std::runtime_error("json parse error at byte " + std::to_string(pos_) + ": " + std::string(message));
    }

    void skip_ws() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c != ' ' && c != '\n' && c != '\r' && c != '\t') break;
            ++pos_;
        }
    }

    bool consume(char c) {
        skip_ws();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    void expect(char c) {
        if (!consume(c)) fail(std::string("expected '") + c + "'");
    }

    Json parse_value() {
        skip_ws();
        if (pos_ >= text_.size()) fail("expected value");
        switch (text_[pos_]) {
            case 'n': return parse_literal("null", Json(nullptr));
            case 't': return parse_literal("true", Json(true));
            case 'f': return parse_literal("false", Json(false));
            case '"': return Json(parse_string());
            case '[': return parse_array();
            case '{': return parse_object();
            default:
                if (text_[pos_] == '-' || (text_[pos_] >= '0' && text_[pos_] <= '9')) return Json(parse_number());
                fail("invalid value");
        }
    }

    Json parse_literal(std::string_view literal, Json result) {
        if (text_.substr(pos_, literal.size()) != literal) fail("invalid literal");
        pos_ += literal.size();
        return result;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7fU) out.push_back(static_cast<char>(cp));
        else if (cp <= 0x7ffU) {
            out.push_back(static_cast<char>(0xc0U | (cp >> 6U)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3fU)));
        } else if (cp <= 0xffffU) {
            out.push_back(static_cast<char>(0xe0U | (cp >> 12U)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3fU)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3fU)));
        } else {
            out.push_back(static_cast<char>(0xf0U | (cp >> 18U)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 12U) & 0x3fU)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3fU)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3fU)));
        }
    }

    std::uint32_t parse_hex4() {
        if (pos_ + 4 > text_.size()) fail("incomplete unicode escape");
        std::uint32_t cp{};
        for (int i = 0; i < 4; ++i) {
            const char h = text_[pos_++];
            cp <<= 4U;
            if (h >= '0' && h <= '9') cp |= static_cast<std::uint32_t>(h - '0');
            else if (h >= 'a' && h <= 'f') cp |= static_cast<std::uint32_t>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') cp |= static_cast<std::uint32_t>(h - 'A' + 10);
            else fail("invalid unicode escape");
        }
        return cp;
    }

    std::string parse_string() {
        expect('"');
        std::string out;
        while (pos_ < text_.size()) {
            char c = text_[pos_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in string");
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= text_.size()) fail("incomplete escape");
            char esc = text_[pos_++];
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
                    std::uint32_t cp=parse_hex4();
                    if(cp>=0xD800U && cp<=0xDBFFU) {
                        if(pos_+2>text_.size() || text_[pos_]!='\\' || text_[pos_+1]!='u')
                            fail("high surrogate must be followed by a low surrogate");
                        pos_+=2;
                        const auto low=parse_hex4();
                        if(low<0xDC00U || low>0xDFFFU) fail("invalid low surrogate");
                        cp=0x10000U+((cp-0xD800U)<<10U)+(low-0xDC00U);
                    } else if(cp>=0xDC00U && cp<=0xDFFFU) {
                        fail("isolated low surrogate");
                    }
                    append_utf8(out, cp);
                    break;
                }
                default: fail("invalid escape");
            }
        }
        fail("unterminated string");
    }

    double parse_number() {
        const std::size_t begin = pos_;
        if (text_[pos_] == '-') ++pos_;
        if (pos_ >= text_.size()) fail("invalid number");
        if (text_[pos_] == '0') ++pos_;
        else {
            if (text_[pos_] < '1' || text_[pos_] > '9') fail("invalid number");
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') fail("invalid fraction");
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') fail("invalid exponent");
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        double value{};
        const auto token = text_.substr(begin, pos_ - begin);
        auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
        if (ec != std::errc{} || ptr != token.data() + token.size()) {
            // libstdc++ implementations without floating from_chars support still reach here.
            std::string owned(token);
            char* end{};
            value = std::strtod(owned.c_str(), &end);
            if (end != owned.c_str() + owned.size()) fail("invalid numeric conversion");
        }
        if(!std::isfinite(value)) fail("number is outside the finite JSON numeric range");
        return value;
    }

    Json parse_array() {
        expect('[');
        Json::array out;
        skip_ws();
        if (consume(']')) return Json(std::move(out));
        for (;;) {
            out.push_back(parse_value());
            if (consume(']')) break;
            expect(',');
        }
        return Json(std::move(out));
    }

    Json parse_object() {
        expect('{');
        Json::object out;
        skip_ws();
        if (consume('}')) return Json(std::move(out));
        for (;;) {
            skip_ws();
            if (pos_ >= text_.size() || text_[pos_] != '"') fail("object key must be a string");
            auto key = parse_string();
            expect(':');
            out.insert_or_assign(std::move(key), parse_value());
            if (consume('}')) break;
            expect(',');
        }
        return Json(std::move(out));
    }
};

void dump_indent(std::string& out, int count) {
    out.append(static_cast<std::size_t>(count), ' ');
}

void dump_string(std::string& out, std::string_view value) {
    out.push_back('"');
    for (const char character : value) {
        const auto c = static_cast<unsigned char>(character);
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
                    constexpr char hex[] = "0123456789abcdef";
                    out += "\\u00";
                    out.push_back(hex[(c >> 4U) & 0xfU]);
                    out.push_back(hex[c & 0xfU]);
                } else out.push_back(static_cast<char>(c));
        }
    }
    out.push_back('"');
}

void dump_value(const Json& json, std::string& out, int indent, int depth) {
    if (json.is_null()) { out += "null"; return; }
    if (json.is_bool()) { out += json.as_bool() ? "true" : "false"; return; }
    if (json.is_number()) {
        const double n = json.as_number();
        if (!std::isfinite(n)) throw std::runtime_error("cannot serialize non-finite JSON number");
        if (std::floor(n) == n && std::abs(n) <= 9007199254740991.0) {
            out += std::to_string(static_cast<std::int64_t>(n));
        } else {
            std::ostringstream ss;
            ss << std::setprecision(17) << n;
            out += ss.str();
        }
        return;
    }
    if (json.is_string()) { dump_string(out, json.as_string()); return; }
    if (json.is_array()) {
        const auto& a = json.as_array();
        out.push_back('[');
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (i) out.push_back(',');
            if (indent > 0) { out.push_back('\n'); dump_indent(out, (depth + 1) * indent); }
            dump_value(a[i], out, indent, depth + 1);
        }
        if (!a.empty() && indent > 0) { out.push_back('\n'); dump_indent(out, depth * indent); }
        out.push_back(']');
        return;
    }
    const auto& o = json.as_object();
    out.push_back('{');
    std::size_t i{};
    for (const auto& [key, value] : o) {
        if (i++) out.push_back(',');
        if (indent > 0) { out.push_back('\n'); dump_indent(out, (depth + 1) * indent); }
        dump_string(out, key);
        out += indent > 0 ? ": " : ":";
        dump_value(value, out, indent, depth + 1);
    }
    if (!o.empty() && indent > 0) { out.push_back('\n'); dump_indent(out, depth * indent); }
    out.push_back('}');
}

template <class T>
const T& checked_get(const Json::value_type& value, std::string_view expected) {
    if (const auto* ptr = std::get_if<T>(&value)) return *ptr;
    throw std::runtime_error("json type mismatch: expected " + std::string(expected));
}

template <class T>
T& checked_get(Json::value_type& value, std::string_view expected) {
    if (auto* ptr = std::get_if<T>(&value)) return *ptr;
    throw std::runtime_error("json type mismatch: expected " + std::string(expected));
}

} // namespace

bool Json::as_bool() const { return checked_get<bool>(value_, "bool"); }
double Json::as_number() const { return checked_get<double>(value_, "number"); }
int Json::as_int() const {
    const double n=as_number();
    if(!std::isfinite(n) || std::floor(n)!=n || n<static_cast<double>(std::numeric_limits<int>::min()) || n>static_cast<double>(std::numeric_limits<int>::max()))
        throw std::runtime_error("json number is not representable as int");
    return static_cast<int>(n);
}
std::int64_t Json::as_i64() const {
    const double n=as_number();
    // INT64_MAX is not exactly representable as double: converting it rounds
    // to 2^63.  Use a half-open upper bound so the double value 2^63 cannot
    // slip through and make the subsequent integer conversion undefined.
    constexpr double min_i64=-9223372036854775808.0;
    constexpr double one_past_max_i64=9223372036854775808.0;
    if(!std::isfinite(n) || std::floor(n)!=n || n<min_i64 || n>=one_past_max_i64)
        throw std::runtime_error("json number is not representable as int64");
    return static_cast<std::int64_t>(n);
}
const std::string& Json::as_string() const { return checked_get<std::string>(value_, "string"); }
const Json::array& Json::as_array() const { return checked_get<array>(value_, "array"); }
Json::array& Json::as_array() { return checked_get<array>(value_, "array"); }
const Json::object& Json::as_object() const { return checked_get<object>(value_, "object"); }
Json::object& Json::as_object() { return checked_get<object>(value_, "object"); }

bool Json::contains(std::string_view key) const {
    if (!is_object()) return false;
    return as_object().contains(key);
}

const Json& Json::at(std::string_view key) const {
    const auto& o = as_object();
    auto it = o.find(key);
    if (it == o.end()) throw std::out_of_range("json object has no key: " + std::string(key));
    return it->second;
}

Json& Json::at(std::string_view key) {
    auto& o = as_object();
    auto it = o.find(key);
    if (it == o.end()) throw std::out_of_range("json object has no key: " + std::string(key));
    return it->second;
}

Json& Json::operator[](std::string key) {
    if (is_null()) value_ = object{};
    return as_object()[std::move(key)];
}

Json Json::parse(std::string_view text) { return Parser(text).parse_document(); }

Json Json::load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("failed to open json: " + path.string());
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return parse(text);
}

std::string Json::dump(int indent) const {
    std::string out;
    dump_value(*this, out, indent, 0);
    return out;
}

void Json::save(const std::filesystem::path& path, int indent) const {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("failed to write json: " + path.string());
    file << dump(indent) << '\n';
}

std::string json_string(const Json& value, std::string_view key, std::string fallback) {
    if (!value.is_object() || !value.contains(key)) return fallback;
    const auto& item = value.at(key);
    return item.is_string() ? item.as_string() : fallback;
}

int json_int(const Json& value, std::string_view key, int fallback) {
    if (!value.is_object() || !value.contains(key)) return fallback;
    const auto& item = value.at(key);
    return item.is_number() ? item.as_int() : fallback;
}

double json_number(const Json& value, std::string_view key, double fallback) {
    if (!value.is_object() || !value.contains(key)) return fallback;
    const auto& item = value.at(key);
    return item.is_number() ? item.as_number() : fallback;
}

bool json_bool(const Json& value, std::string_view key, bool fallback) {
    if (!value.is_object() || !value.contains(key)) return fallback;
    const auto& item = value.at(key);
    return item.is_bool() ? item.as_bool() : fallback;
}

} // namespace dls
