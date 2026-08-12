#include "dls/logic.hpp"

#include <stdexcept>

namespace dls {

SignalValue::BitState SignalValue::state_from_level(LogicLevel level) noexcept {
    switch (level) {
        case LogicLevel::Low: return {0b01};
        case LogicLevel::High: return {0b10};
        case LogicLevel::Disconnected: return {0b00};
        case LogicLevel::Contention: return {0b11};
    }
    return {0b11};
}

LogicLevel SignalValue::level_from_state(BitState state) noexcept {
    switch (state.mask & 0b11U) {
        case 0b00: return LogicLevel::Disconnected;
        case 0b01: return LogicLevel::Low;
        case 0b10: return LogicLevel::High;
        case 0b11: return LogicLevel::Contention;
    }
    return LogicLevel::Contention;
}

SignalValue::SignalValue() noexcept { bits_.fill(state_from_level(LogicLevel::Disconnected)); }

SignalValue::SignalValue(int width, LogicLevel fill) : width_(static_cast<std::uint8_t>(width)) {
    validate_width(width);
    bits_.fill(state_from_level(LogicLevel::Disconnected));
    for (int i = 0; i < width; ++i) bits_[static_cast<std::size_t>(i)] = state_from_level(fill);
}

void SignalValue::validate_width(int width) {
    if (width <= 0 || width > static_cast<int>(capacity)) throw std::invalid_argument("signal width must be in [1, 16]");
}

SignalValue SignalValue::filled(int width, LogicLevel level) { return SignalValue(width, level); }
SignalValue SignalValue::low(int width) { return SignalValue(width, LogicLevel::Low); }
SignalValue SignalValue::disconnected(int width) { return SignalValue(width, LogicLevel::Disconnected); }
SignalValue SignalValue::contention(int width) { return SignalValue(width, LogicLevel::Contention); }
SignalValue SignalValue::from_bit(LogicLevel level) { return SignalValue(1, level); }

SignalValue SignalValue::from_unsigned(std::uint16_t value, int width) {
    SignalValue out(width, LogicLevel::Low);
    for (int i = 0; i < width; ++i) {
        out.bits_[static_cast<std::size_t>(i)] = state_from_level(((value >> i) & 1U) ? LogicLevel::High : LogicLevel::Low);
    }
    return out;
}

LogicLevel SignalValue::operator[](std::size_t index) const noexcept {
    return index < width_ ? level_from_state(bits_[index]) : LogicLevel::Disconnected;
}

bool SignalValue::all(LogicLevel level) const noexcept { for (std::size_t i = 0; i < width_; ++i) if ((*this)[i] != level) return false; return true; }
bool SignalValue::any(LogicLevel level) const noexcept { for (std::size_t i = 0; i < width_; ++i) if ((*this)[i] == level) return true; return false; }
bool SignalValue::is_binary() const noexcept { for (std::size_t i = 0; i < width_; ++i) if (!dls::is_binary((*this)[i])) return false; return true; }
std::optional<std::uint16_t> SignalValue::as_unsigned() const noexcept { if (!is_binary()) return std::nullopt; std::uint16_t v{}; for (std::size_t i = 0; i < width_; ++i) if ((*this)[i] == LogicLevel::High) v |= static_cast<std::uint16_t>(1U << i); return v; }
std::uint16_t SignalValue::binary_value_or(std::uint16_t fallback) const noexcept { if (auto v = as_unsigned()) return *v; return fallback; }

SignalValue SignalValue::with_bit(std::size_t index, LogicLevel level) const { if (index >= width_) throw std::out_of_range("signal bit index outside signal width"); auto out = *this; out.bits_[index] = state_from_level(level); return out; }
SignalValue SignalValue::slice(int lsb, int width) const { validate_width(width); if (lsb < 0 || lsb + width > this->width()) throw std::out_of_range("signal slice outside source width"); SignalValue out(width, LogicLevel::Disconnected); for (int i = 0; i < width; ++i) out.bits_[static_cast<std::size_t>(i)] = bits_[static_cast<std::size_t>(lsb + i)]; return out; }
SignalValue SignalValue::concat(SignalValue high, SignalValue low) { const int total = high.width() + low.width(); validate_width(total); SignalValue out(total, LogicLevel::Disconnected); for (int i = 0; i < low.width(); ++i) out.bits_[static_cast<std::size_t>(i)] = low.bits_[static_cast<std::size_t>(i)]; for (int i = 0; i < high.width(); ++i) out.bits_[static_cast<std::size_t>(low.width() + i)] = high.bits_[static_cast<std::size_t>(i)]; return out; }
std::string SignalValue::bit_string() const { std::string out; out.reserve(width_); for (int i = width() - 1; i >= 0; --i) out.push_back(logic_symbol((*this)[static_cast<std::size_t>(i)])); return out; }

namespace { void require_same_width(const SignalValue& a, const SignalValue& b, const char* op) { if (a.width() != b.width()) throw std::invalid_argument(std::string("cannot ") + op + " signals of different widths"); } }

SignalValue operator~(SignalValue value) { for (int i = 0; i < value.width(); ++i) { const auto k = static_cast<std::size_t>(i); value.bits_[k] = SignalValue::state_from_level(~value[k]); } return value; }
SignalValue& SignalValue::operator&=(const SignalValue& rhs) { require_same_width(*this, rhs, "AND"); for (int i = 0; i < width(); ++i) { const auto k = static_cast<std::size_t>(i); bits_[k] = state_from_level((*this)[k] & rhs[k]); } return *this; }
SignalValue& SignalValue::operator|=(const SignalValue& rhs) { require_same_width(*this, rhs, "OR"); for (int i = 0; i < width(); ++i) { const auto k = static_cast<std::size_t>(i); bits_[k] = state_from_level((*this)[k] | rhs[k]); } return *this; }
SignalValue& SignalValue::operator^=(const SignalValue& rhs) { require_same_width(*this, rhs, "XOR"); for (int i = 0; i < width(); ++i) { const auto k = static_cast<std::size_t>(i); bits_[k] = state_from_level((*this)[k] ^ rhs[k]); } return *this; }
SignalValue operator&(SignalValue lhs, const SignalValue& rhs) { lhs &= rhs; return lhs; }
SignalValue operator|(SignalValue lhs, const SignalValue& rhs) { lhs |= rhs; return lhs; }
SignalValue operator^(SignalValue lhs, const SignalValue& rhs) { lhs ^= rhs; return lhs; }

SignalValue resolve(SignalValue lhs, const SignalValue& rhs) {
    require_same_width(lhs, rhs, "resolve");
    for (int i = 0; i < lhs.width(); ++i) {
        const auto k = static_cast<std::size_t>(i);
        lhs.bits_[k].mask |= rhs.bits_[k].mask;
    }
    return lhs;
}

} // namespace dls
