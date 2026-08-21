#include "dls/instruction_memory.hpp"

#include <cstddef>

namespace dls {

void InstructionMemory::load(const std::array<std::uint16_t, 256>& image) noexcept {
    for (std::size_t address = 0; address < capacitors_.size(); ++address) {
        for (std::size_t bit = 0; bit < capacitors_[address].size(); ++bit)
            capacitors_[address][bit] = static_cast<std::uint8_t>((image[address] >> bit) & 1U);
    }
    reset_runtime();
}

void InstructionMemory::reset_runtime() noexcept {
    for (auto& line : cache_) line = {};
    pending_.reset();
    dram_reads_ = 0;
    dram_wait_cycles_ = 0;
    cache_hits_ = 0;
    cache_misses_ = 0;
    cache_line_fills_ = 0;
}

void InstructionMemory::tick() noexcept {
    if (!pending_ || pending_->remaining <= 0) return;
    --pending_->remaining;
    ++dram_wait_cycles_;
    if (pending_->remaining == 0 && pending_->kind == RequestKind::CacheLine) {
        const auto line_base = pending_->address;
        complete_cache_fill(line_base);
        pending_.reset();
    }
}

std::optional<std::uint16_t> InstructionMemory::read_dram(std::uint8_t address) noexcept {
    if (pending_) {
        if (pending_->kind != RequestKind::DramWord || pending_->address != address) {
            pending_.reset();
        } else if (pending_->remaining == 0) {
            const auto word = read_capacitors(address);
            ++dram_reads_;
            pending_.reset();
            return word;
        } else {
            return std::nullopt;
        }
    }
    pending_ = PendingRequest{RequestKind::DramWord, address, dram_read_cycles};
    return std::nullopt;
}

std::optional<std::uint16_t> InstructionMemory::read_cached(std::uint8_t address) noexcept {
    const auto line_number = static_cast<unsigned>(address) / cache_line_words;
    const auto index = line_number % cache_line_count;
    const auto tag = static_cast<std::uint8_t>(line_number / cache_line_count);
    const auto offset = static_cast<unsigned>(address) % cache_line_words;
    auto& line = cache_[index];

    if (line.valid && line.tag == tag) {
        ++cache_hits_;
        return line.words[offset];
    }

    const auto line_base = static_cast<std::uint8_t>(static_cast<unsigned>(address) & ~(cache_line_words - 1U));
    if (!pending_ || pending_->kind != RequestKind::CacheLine || pending_->address != line_base) {
        pending_ = PendingRequest{RequestKind::CacheLine, line_base, cache_refill_cycles};
        ++cache_misses_;
    }
    if (pending_->remaining > 0) return std::nullopt;

    pending_.reset();
    ++cache_hits_;
    return cache_[index].words[offset];
}

std::uint16_t InstructionMemory::inspect(std::uint8_t address) const noexcept {
    return read_capacitors(address);
}

void InstructionMemory::cancel_request() noexcept {
    pending_.reset();
}

std::uint16_t InstructionMemory::read_capacitors(std::uint8_t address) const noexcept {
    std::uint16_t word = 0;
    for (std::size_t bit = 0; bit < capacitors_[address].size(); ++bit) {
        const auto charge = static_cast<unsigned>(capacitors_[address][bit] & 1U);
        word |= static_cast<std::uint16_t>(charge << bit);
    }
    return word;
}

void InstructionMemory::complete_cache_fill(std::uint8_t line_base) noexcept {
    const auto line_number = static_cast<unsigned>(line_base) / cache_line_words;
    auto& line = cache_[line_number % cache_line_count];
    line.valid = true;
    line.tag = static_cast<std::uint8_t>(line_number / cache_line_count);
    for (int offset = 0; offset < cache_line_words; ++offset)
        line.words[static_cast<std::size_t>(offset)] = read_capacitors(static_cast<std::uint8_t>(line_base + offset));
    dram_reads_ += cache_line_words;
    ++cache_line_fills_;
}

} // namespace dls
