#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace dls {

// Runtime signal states deliberately match the circuit editor's observable
// electrical vocabulary.  There is no generic "unknown" state:
//
//   Low / High     stable driven binary values
//   Disconnected   no active driver contributes a value
//   Contention     incompatible/unstable active values are present
//
// Sequential circuits are deterministically power-on initialized by the
// simulator; non-settling feedback is diagnosed separately and projected to
// Contention rather than introducing a fifth signal value.
enum class LogicLevel : std::uint8_t {
    Low,
    High,
    Disconnected,
    Contention,
};

[[nodiscard]] constexpr char logic_symbol(LogicLevel level) noexcept {
    switch (level) {
        case LogicLevel::Low: return '0';
        case LogicLevel::High: return '1';
        case LogicLevel::Disconnected: return 'D';
        case LogicLevel::Contention: return '!';
    }
    return '!';
}

[[nodiscard]] constexpr bool is_binary(LogicLevel value) noexcept {
    return value == LogicLevel::Low || value == LogicLevel::High;
}

// Boolean operators are a conservative lifting of binary logic. A disconnected
// operand carries no Boolean value and therefore remains disconnected. A
// contended operand represents both binary possibilities; controlling values
// can collapse that set (0 & C = 0, 1 | C = 1), otherwise contention remains.
[[nodiscard]] constexpr LogicLevel operator~(LogicLevel value) noexcept {
    switch (value) {
        case LogicLevel::Low: return LogicLevel::High;
        case LogicLevel::High: return LogicLevel::Low;
        case LogicLevel::Disconnected: return LogicLevel::Disconnected;
        case LogicLevel::Contention: return LogicLevel::Contention;
    }
    return LogicLevel::Contention;
}

[[nodiscard]] constexpr LogicLevel operator&(LogicLevel lhs, LogicLevel rhs) noexcept {
    if (lhs == LogicLevel::Disconnected || rhs == LogicLevel::Disconnected) return LogicLevel::Disconnected;
    if (lhs == LogicLevel::Low || rhs == LogicLevel::Low) return LogicLevel::Low;
    if (lhs == LogicLevel::High && rhs == LogicLevel::High) return LogicLevel::High;
    return LogicLevel::Contention;
}

[[nodiscard]] constexpr LogicLevel operator|(LogicLevel lhs, LogicLevel rhs) noexcept {
    if (lhs == LogicLevel::Disconnected || rhs == LogicLevel::Disconnected) return LogicLevel::Disconnected;
    if (lhs == LogicLevel::High || rhs == LogicLevel::High) return LogicLevel::High;
    if (lhs == LogicLevel::Low && rhs == LogicLevel::Low) return LogicLevel::Low;
    return LogicLevel::Contention;
}

[[nodiscard]] constexpr LogicLevel operator^(LogicLevel lhs, LogicLevel rhs) noexcept {
    if (lhs == LogicLevel::Disconnected || rhs == LogicLevel::Disconnected) return LogicLevel::Disconnected;
    if (!is_binary(lhs) || !is_binary(rhs)) return LogicLevel::Contention;
    return lhs == rhs ? LogicLevel::Low : LogicLevel::High;
}

constexpr LogicLevel& operator&=(LogicLevel& lhs, LogicLevel rhs) noexcept { lhs = lhs & rhs; return lhs; }
constexpr LogicLevel& operator|=(LogicLevel& lhs, LogicLevel rhs) noexcept { lhs = lhs | rhs; return lhs; }
constexpr LogicLevel& operator^=(LogicLevel& lhs, LogicLevel rhs) noexcept { lhs = lhs ^ rhs; return lhs; }

class SignalValue {
public:
    static constexpr std::size_t capacity = 16;

    SignalValue() noexcept;

    [[nodiscard]] static SignalValue filled(int width, LogicLevel level);
    [[nodiscard]] static SignalValue low(int width);
    [[nodiscard]] static SignalValue disconnected(int width);
    [[nodiscard]] static SignalValue contention(int width);
    [[nodiscard]] static SignalValue from_unsigned(std::uint16_t value, int width);
    [[nodiscard]] static SignalValue from_bit(LogicLevel level);

    [[nodiscard]] int width() const noexcept { return static_cast<int>(width_); }
    [[nodiscard]] LogicLevel operator[](std::size_t index) const noexcept;

    [[nodiscard]] bool all(LogicLevel level) const noexcept;
    [[nodiscard]] bool any(LogicLevel level) const noexcept;
    [[nodiscard]] bool is_binary() const noexcept;
    [[nodiscard]] std::optional<std::uint16_t> as_unsigned() const noexcept;
    [[nodiscard]] std::uint16_t binary_value_or(std::uint16_t fallback = 0) const noexcept;

    [[nodiscard]] SignalValue with_bit(std::size_t index, LogicLevel level) const;
    [[nodiscard]] SignalValue slice(int least_significant_bit, int width) const;
    [[nodiscard]] static SignalValue concat(SignalValue high, SignalValue low);

    [[nodiscard]] std::string bit_string() const;

    SignalValue& operator&=(const SignalValue& rhs);
    SignalValue& operator|=(const SignalValue& rhs);
    SignalValue& operator^=(const SignalValue& rhs);

    friend bool operator==(const SignalValue&, const SignalValue&) noexcept = default;
    friend SignalValue operator~(SignalValue value);
    friend SignalValue operator&(SignalValue lhs, const SignalValue& rhs);
    friend SignalValue operator|(SignalValue lhs, const SignalValue& rhs);
    friend SignalValue operator^(SignalValue lhs, const SignalValue& rhs);
    friend SignalValue resolve(SignalValue lhs, const SignalValue& rhs);

private:
    struct BitState {
        // bit 0: a low drive is present; bit 1: a high drive is present.
        // OR is the electrical join, so resolution is associative,
        // commutative and idempotent.  00=D, 01=0, 10=1, 11=contention.
        std::uint8_t mask{};
        friend bool operator==(BitState, BitState) noexcept = default;
    };

    explicit SignalValue(int width, LogicLevel fill);
    static void validate_width(int width);
    [[nodiscard]] static BitState state_from_level(LogicLevel level) noexcept;
    [[nodiscard]] static LogicLevel level_from_state(BitState state) noexcept;

    std::array<BitState, capacity> bits_{};
    std::uint8_t width_{1};
};

[[nodiscard]] SignalValue operator~(SignalValue value);
[[nodiscard]] SignalValue operator&(SignalValue lhs, const SignalValue& rhs);
[[nodiscard]] SignalValue operator|(SignalValue lhs, const SignalValue& rhs);
[[nodiscard]] SignalValue operator^(SignalValue lhs, const SignalValue& rhs);
[[nodiscard]] SignalValue resolve(SignalValue lhs, const SignalValue& rhs);

} // namespace dls
