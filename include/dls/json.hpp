#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace dls {

class Json {
public:
    using array = std::vector<Json>;
    using object = std::map<std::string, Json, std::less<>>;
    using value_type = std::variant<std::nullptr_t, bool, double, std::string, array, object>;

    Json() : value_(nullptr) {}
    Json(std::nullptr_t) : value_(nullptr) {}
    Json(bool v) : value_(v) {}
    Json(int v) : value_(static_cast<double>(v)) {}
    Json(std::int64_t v) : value_(static_cast<double>(v)) {}
    Json(double v) : value_(v) {}
    Json(std::string v) : value_(std::move(v)) {}
    Json(const char* v) : value_(std::string(v)) {}
    Json(array v) : value_(std::move(v)) {}
    Json(object v) : value_(std::move(v)) {}

    [[nodiscard]] bool is_null() const noexcept { return std::holds_alternative<std::nullptr_t>(value_); }
    [[nodiscard]] bool is_bool() const noexcept { return std::holds_alternative<bool>(value_); }
    [[nodiscard]] bool is_number() const noexcept { return std::holds_alternative<double>(value_); }
    [[nodiscard]] bool is_string() const noexcept { return std::holds_alternative<std::string>(value_); }
    [[nodiscard]] bool is_array() const noexcept { return std::holds_alternative<array>(value_); }
    [[nodiscard]] bool is_object() const noexcept { return std::holds_alternative<object>(value_); }

    [[nodiscard]] bool as_bool() const;
    [[nodiscard]] double as_number() const;
    [[nodiscard]] int as_int() const;
    [[nodiscard]] std::int64_t as_i64() const;
    [[nodiscard]] const std::string& as_string() const;
    [[nodiscard]] const array& as_array() const;
    [[nodiscard]] array& as_array();
    [[nodiscard]] const object& as_object() const;
    [[nodiscard]] object& as_object();

    [[nodiscard]] bool contains(std::string_view key) const;
    [[nodiscard]] const Json& at(std::string_view key) const;
    [[nodiscard]] Json& at(std::string_view key);
    Json& operator[](std::string key);

    [[nodiscard]] const value_type& value() const noexcept { return value_; }

    static Json parse(std::string_view text);
    static Json load(const std::filesystem::path& path);
    [[nodiscard]] std::string dump(int indent = 2) const;
    void save(const std::filesystem::path& path, int indent = 2) const;

private:
    value_type value_;
};

std::string json_string(const Json& value, std::string_view key, std::string fallback = {});
int json_int(const Json& value, std::string_view key, int fallback = 0);
double json_number(const Json& value, std::string_view key, double fallback = 0.0);
bool json_bool(const Json& value, std::string_view key, bool fallback = false);

} // namespace dls
