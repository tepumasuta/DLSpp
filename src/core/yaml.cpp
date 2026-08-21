#include "dls/yaml.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dls {
namespace {

struct Line {
    int indent{};
    std::string text;
    std::size_t number{};
};

std::string_view trim(std::string_view value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.remove_prefix(1);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.remove_suffix(1);
    return value;
}

std::string strip_comment(std::string_view line) {
    bool single = false;
    bool double_quote = false;
    int square = 0;
    int curly = 0;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (single) {
            if (c == '\'' && i + 1 < line.size() && line[i + 1] == '\'') ++i;
            else if (c == '\'') single = false;
            continue;
        }
        if (double_quote) {
            if (c == '\\') ++i;
            else if (c == '"') double_quote = false;
            continue;
        }
        if (c == '\'') single = true;
        else if (c == '"') double_quote = true;
        else if (c == '[') ++square;
        else if (c == ']') --square;
        else if (c == '{') ++curly;
        else if (c == '}') --curly;
        else if (c == '#' && square == 0 && curly == 0 && (i == 0 || std::isspace(static_cast<unsigned char>(line[i - 1])))) {
            line = line.substr(0, i);
            break;
        }
    }
    const auto clean = trim(line);
    return std::string(clean);
}

std::vector<Line> lex_lines(std::string_view text) {
    std::vector<Line> lines;
    std::size_t start = 0;
    std::size_t number = 1;
    while (start <= text.size()) {
        auto end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        auto raw = text.substr(start, end - start);
        if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);
        int indent = 0;
        while (static_cast<std::size_t>(indent) < raw.size() && raw[static_cast<std::size_t>(indent)] == ' ') ++indent;
        if (static_cast<std::size_t>(indent) < raw.size() && raw[static_cast<std::size_t>(indent)] == '\t') {
            throw std::runtime_error("yaml parse error at line " + std::to_string(number) + ": tabs are not allowed for indentation");
        }
        const auto content = strip_comment(raw.substr(static_cast<std::size_t>(indent)));
        if (!content.empty() && content != "---" && content != "...") lines.push_back({indent, content, number});
        if (end == text.size()) break;
        start = end + 1;
        ++number;
    }
    return lines;
}

std::size_t delimiter(std::string_view text, char wanted) {
    bool single = false;
    bool double_quote = false;
    int square = 0;
    int curly = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (single) {
            if (c == '\'' && i + 1 < text.size() && text[i + 1] == '\'') ++i;
            else if (c == '\'') single = false;
            continue;
        }
        if (double_quote) {
            if (c == '\\') ++i;
            else if (c == '"') double_quote = false;
            continue;
        }
        if (c == '\'') single = true;
        else if (c == '"') double_quote = true;
        else if (c == '[') ++square;
        else if (c == ']') --square;
        else if (c == '{') ++curly;
        else if (c == '}') --curly;
        else if (c == wanted && square == 0 && curly == 0) return i;
    }
    return std::string_view::npos;
}

std::vector<std::string_view> split_flow(std::string_view text) {
    std::vector<std::string_view> parts;
    std::size_t begin = 0;
    while (begin <= text.size()) {
        const auto rest = text.substr(begin);
        const auto pos = delimiter(rest, ',');
        if (pos == std::string_view::npos) {
            parts.push_back(trim(rest));
            break;
        }
        parts.push_back(trim(rest.substr(0, pos)));
        begin += pos + 1;
    }
    return parts;
}

Json parse_scalar(std::string_view text);

Json parse_flow_sequence(std::string_view text) {
    Json::array out;
    const auto body = trim(text.substr(1, text.size() - 2));
    if (body.empty()) return out;
    for (const auto part : split_flow(body)) {
        if (part.empty()) throw std::runtime_error("yaml parse error: empty flow-sequence item");
        out.push_back(parse_scalar(part));
    }
    return out;
}

Json parse_flow_mapping(std::string_view text) {
    Json::object out;
    const auto body = trim(text.substr(1, text.size() - 2));
    if (body.empty()) return out;
    for (const auto part : split_flow(body)) {
        const auto colon = delimiter(part, ':');
        if (colon == std::string_view::npos) throw std::runtime_error("yaml parse error: flow mapping entry has no ':'");
        auto key_text = trim(part.substr(0, colon));
        auto value_text = trim(part.substr(colon + 1));
        const auto key_value = parse_scalar(key_text);
        if (!key_value.is_string()) throw std::runtime_error("yaml parse error: mapping key must be a string");
        out[key_value.as_string()] = parse_scalar(value_text);
    }
    return out;
}

Json parse_scalar(std::string_view text) {
    text = trim(text);
    if (text.empty()) return Json(nullptr);
    if (text == "null" || text == "Null" || text == "NULL" || text == "~") return Json(nullptr);
    if (text == "true" || text == "True" || text == "TRUE") return Json(true);
    if (text == "false" || text == "False" || text == "FALSE") return Json(false);
    if (text.front() == '[' && text.back() == ']') return parse_flow_sequence(text);
    if (text.front() == '{' && text.back() == '}') return parse_flow_mapping(text);
    if (text.front() == '"') {
        if (text.back() != '"') throw std::runtime_error("yaml parse error: unterminated double-quoted scalar");
        return Json::parse(text);
    }
    if (text.front() == '\'') {
        if (text.size() < 2 || text.back() != '\'') throw std::runtime_error("yaml parse error: unterminated single-quoted scalar");
        std::string out;
        for (std::size_t i = 1; i + 1 < text.size(); ++i) {
            if (text[i] == '\'' && i + 1 < text.size() - 1 && text[i + 1] == '\'') {
                out.push_back('\'');
                ++i;
            } else out.push_back(text[i]);
        }
        return Json(std::move(out));
    }

    if (text.front() == '-' || text.front() == '+' || text.front() == '.' || std::isdigit(static_cast<unsigned char>(text.front()))) {
        try {
            const auto parsed = Json::parse(text);
            if (parsed.is_number()) return parsed;
        } catch (const std::exception&) {
            // Plain scalars such as "01-ALU" are strings, not malformed numbers.
        }
    }
    return Json(std::string(text));
}

std::pair<std::string, std::string_view> split_mapping_entry(const Line& line, std::string_view text) {
    const auto colon = delimiter(text, ':');
    if (colon == std::string_view::npos) {
        throw std::runtime_error("yaml parse error at line " + std::to_string(line.number) + ": mapping entry has no ':'");
    }
    auto key_text = trim(text.substr(0, colon));
    auto value_text = trim(text.substr(colon + 1));
    if (key_text.empty()) throw std::runtime_error("yaml parse error at line " + std::to_string(line.number) + ": empty mapping key");
    const auto key_value = parse_scalar(key_text);
    if (!key_value.is_string()) throw std::runtime_error("yaml parse error at line " + std::to_string(line.number) + ": mapping key must be a string");
    return {key_value.as_string(), value_text};
}

class Parser {
public:
    explicit Parser(std::vector<Line> lines) : lines_(std::move(lines)) {}

    Json parse() {
        if (lines_.empty()) return Json(nullptr);
        if (lines_.front().indent != 0) fail(lines_.front(), "document must start at indentation zero");
        auto value = parse_node(0);
        if (index_ != lines_.size()) fail(lines_[index_], "unexpected trailing content");
        return value;
    }

private:
    std::vector<Line> lines_;
    std::size_t index_{};

    [[noreturn]] void fail(const Line& line, std::string_view message) const {
        throw std::runtime_error("yaml parse error at line " + std::to_string(line.number) + ": " + std::string(message));
    }

    Json parse_node(int indent) {
        if (index_ >= lines_.size()) return Json(nullptr);
        if (lines_[index_].indent != indent) fail(lines_[index_], "unexpected indentation");
        if (lines_[index_].text == "-" || lines_[index_].text.starts_with("- ")) return parse_sequence(indent);
        return parse_mapping(indent);
    }

    Json parse_mapping(int indent) {
        Json::object out;
        while (index_ < lines_.size() && lines_[index_].indent == indent && lines_[index_].text != "-" && !lines_[index_].text.starts_with("- ")) {
            const auto line = lines_[index_++];
            auto [key, value_text] = split_mapping_entry(line, line.text);
            Json value;
            if (value_text.empty()) {
                if (index_ < lines_.size() && lines_[index_].indent > indent) value = parse_node(lines_[index_].indent);
                else value = Json(nullptr);
            } else value = parse_scalar(value_text);
            if (!out.emplace(std::move(key), std::move(value)).second) fail(line, "duplicate mapping key");
        }
        return out;
    }

    Json parse_sequence(int indent) {
        Json::array out;
        while (index_ < lines_.size() && lines_[index_].indent == indent && (lines_[index_].text == "-" || lines_[index_].text.starts_with("- "))) {
            const auto line = lines_[index_++];
            const auto rest = trim(std::string_view(line.text).substr(1));
            if (rest.empty()) {
                if (index_ < lines_.size() && lines_[index_].indent > indent) out.push_back(parse_node(lines_[index_].indent));
                else out.emplace_back(nullptr);
                continue;
            }

            const auto colon = delimiter(rest, ':');
            if (colon != std::string_view::npos) {
                Json::object item;
                auto [key, value_text] = split_mapping_entry(line, rest);
                Json value;
                if (value_text.empty()) {
                    if (index_ < lines_.size() && lines_[index_].indent > indent) value = parse_node(lines_[index_].indent);
                    else value = Json(nullptr);
                } else value = parse_scalar(value_text);
                item.emplace(std::move(key), std::move(value));

                if (index_ < lines_.size() && lines_[index_].indent > indent) {
                    const int child_indent = lines_[index_].indent;
                    if (lines_[index_].text == "-" || lines_[index_].text.starts_with("- ")) fail(lines_[index_], "sequence item mapping cannot continue with an anonymous sequence");
                    auto tail = parse_mapping(child_indent);
                    for (auto& [tail_key, tail_value] : tail.as_object()) {
                        if (!item.emplace(tail_key, tail_value).second) fail(line, "duplicate mapping key in sequence item");
                    }
                }
                out.emplace_back(std::move(item));
            } else {
                out.push_back(parse_scalar(rest));
                if (index_ < lines_.size() && lines_[index_].indent > indent) fail(lines_[index_], "scalar sequence item cannot have nested content");
            }
        }
        return out;
    }
};

bool safe_plain(std::string_view value) {
    if (value.empty()) return false;
    std::string lower;
    lower.reserve(value.size());
    for (const char character : value) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    if (lower == "null" || lower == "~" || lower == "true" || lower == "false" ||
        lower == "yes" || lower == "no" || lower == "y" || lower == "n" ||
        lower == "on" || lower == "off") return false;

    const auto first = static_cast<unsigned char>(value.front());
    if (!(std::isalpha(first) || value.front() == '_')) return false;
    for (const char character : value) {
        const auto c = static_cast<unsigned char>(character);
        if (std::isalnum(c) || c == '_' || c == '-' || c == '.' || c == '/') continue;
        return false;
    }
    return true;
}

std::string quote_string(std::string_view value) {
    if (safe_plain(value)) return std::string(value);
    std::string out{"'"};
    for (const char c : value) {
        out.push_back(c);
        if (c == '\'') out.push_back('\'');
    }
    out.push_back('\'');
    return out;
}

std::string scalar_text(const Json& value) {
    if (value.is_null()) return "null";
    if (value.is_bool()) return value.as_bool() ? "true" : "false";
    if (value.is_number()) {
        const double number = value.as_number();
        if (!std::isfinite(number)) throw std::runtime_error("YAML cannot persist non-finite numbers");
        char buffer[64];
        const auto [end, error] = std::to_chars(std::begin(buffer), std::end(buffer), number);
        if (error != std::errc{}) throw std::runtime_error("failed to format YAML number");
        return std::string(buffer, end);
    }
    if (value.is_string()) return quote_string(value.as_string());
    if (value.is_array()) {
        const auto& array = value.as_array();
        const bool flow = array.size() <= 4 && std::all_of(array.begin(), array.end(), [](const Json& item) {
            return item.is_null() || item.is_bool() || item.is_number() || item.is_string();
        });
        if (!flow) return {};
        std::string out{"["};
        for (std::size_t i = 0; i < array.size(); ++i) {
            if (i) out += ", ";
            out += scalar_text(array[i]);
        }
        out += ']';
        return out;
    }
    if (value.is_object() && value.as_object().empty()) return "{}";
    return {};
}

int key_rank(std::string_view key) {
    static constexpr std::string_view order[] = {
        "format", "version", "name", "short_name", "description", "math_model",
        "compatibility", "metadata", "preferences", "chips", "stars", "collections",
        "symbol", "layout", "pins", "inputs", "outputs", "components", "wires", "displays",
        "id", "chip", "label", "group", "semantic", "implementation", "position", "bits", "colour",
        "value_display", "output_colours", "state", "from", "to", "connection", "branch", "points",
        "owner", "pin", "wire", "segment", "size", "name_location", "model", "functional_groups",
        "program_rom_model_backed", "dls", "last_saved", "earliest_compatible", "created_at", "last_saved_at",
        "pin_names", "main", "grid", "snapping", "straight_wires", "simulation", "paused",
        "target_steps_per_second", "steps_per_clock_tick", "open", "collection", "extensions"
    };
    for (std::size_t i = 0; i < std::size(order); ++i) if (key == order[i]) return static_cast<int>(i);
    return 10000;
}

std::vector<std::pair<std::string_view, const Json*>> ordered_entries(const Json::object& object) {
    std::vector<std::pair<std::string_view, const Json*>> out;
    out.reserve(object.size());
    for (const auto& [key, value] : object) out.emplace_back(key, &value);
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        const int ar = key_rank(a.first);
        const int br = key_rank(b.first);
        return ar != br ? ar < br : a.first < b.first;
    });
    return out;
}

void emit(std::ostringstream& out, const Json& value, int indent);

void emit_mapping(std::ostringstream& out, const Json::object& object, int indent, bool first_on_current_line = false) {
    const auto entries = ordered_entries(object);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto [key, child] = entries[i];
        if (!(first_on_current_line && i == 0)) out << std::string(static_cast<std::size_t>(indent), ' ');
        out << quote_string(key) << ':';
        const auto inline_text = scalar_text(*child);
        if (!inline_text.empty()) out << ' ' << inline_text << '\n';
        else {
            out << '\n';
            emit(out, *child, indent + 2);
        }
    }
}

void emit_sequence(std::ostringstream& out, const Json::array& array, int indent) {
    for (const auto& child : array) {
        out << std::string(static_cast<std::size_t>(indent), ' ') << '-';
        const auto inline_text = scalar_text(child);
        if (!inline_text.empty()) {
            out << ' ' << inline_text << '\n';
        } else if (child.is_object() && !child.as_object().empty()) {
            out << ' ';
            emit_mapping(out, child.as_object(), indent + 2, true);
        } else {
            out << '\n';
            emit(out, child, indent + 2);
        }
    }
}

void emit(std::ostringstream& out, const Json& value, int indent) {
    if (value.is_object()) emit_mapping(out, value.as_object(), indent);
    else if (value.is_array()) emit_sequence(out, value.as_array(), indent);
    else out << std::string(static_cast<std::size_t>(indent), ' ') << scalar_text(value) << '\n';
}

} // namespace

Json parse_yaml(std::string_view text) {
    return Parser{lex_lines(text)}.parse();
}

Json load_yaml(const std::filesystem::path& path) {
    std::ifstream input{path, std::ios::binary};
    if (!input) throw std::runtime_error("cannot open YAML file: " + path.string());
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return parse_yaml(buffer.str());
}

std::string dump_yaml(const Json& value) {
    std::ostringstream out;
    emit(out, value, 0);
    return out.str();
}

void save_yaml(const Json& value, const std::filesystem::path& path) {
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream output{temporary, std::ios::binary | std::ios::trunc};
        if (!output) throw std::runtime_error("cannot write YAML file: " + temporary.string());
        output << dump_yaml(value);
        if (!output) {
            std::filesystem::remove(temporary);
            throw std::runtime_error("failed while writing YAML file: " + temporary.string());
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        // std::filesystem::rename replaces files atomically on POSIX.  Some
        // platforms reject an existing destination, so retain a fallback.
        std::filesystem::remove(path, error);
        error.clear();
        std::filesystem::rename(temporary, path, error);
    }
    if (error) {
        std::filesystem::remove(temporary);
        throw std::runtime_error("cannot replace YAML file: " + path.string() + ": " + error.message());
    }
}

} // namespace dls
