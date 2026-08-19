#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace dls {

class InstructionMemory {
public:
    static constexpr int dram_read_cycles = 6;
    static constexpr int cache_line_words = 4;
    static constexpr int cache_line_count = 4;
    static constexpr int cache_refill_cycles = dram_read_cycles + cache_line_words - 1;

    void load(const std::array<std::uint16_t, 256>& image) noexcept;
    void reset_runtime() noexcept;
    void tick() noexcept;

    [[nodiscard]] std::optional<std::uint16_t> read_dram(std::uint8_t address) noexcept;
    [[nodiscard]] std::optional<std::uint16_t> read_cached(std::uint8_t address) noexcept;
    [[nodiscard]] std::uint16_t inspect(std::uint8_t address) const noexcept;

    void cancel_request() noexcept;

    [[nodiscard]] std::uint64_t dram_reads() const noexcept { return dram_reads_; }
    [[nodiscard]] std::uint64_t dram_wait_cycles() const noexcept { return dram_wait_cycles_; }
    [[nodiscard]] std::uint64_t cache_hits() const noexcept { return cache_hits_; }
    [[nodiscard]] std::uint64_t cache_misses() const noexcept { return cache_misses_; }
    [[nodiscard]] std::uint64_t cache_line_fills() const noexcept { return cache_line_fills_; }

private:
    enum class RequestKind : std::uint8_t { DramWord, CacheLine };

    struct PendingRequest {
        RequestKind kind{};
        std::uint8_t address{};
        int remaining{};
    };

    struct CacheLine {
        bool valid{};
        std::uint8_t tag{};
        std::array<std::uint16_t, cache_line_words> words{};
    };

    std::array<std::array<std::uint8_t, 16>, 256> capacitors_{};
    std::array<CacheLine, cache_line_count> cache_{};
    std::optional<PendingRequest> pending_;
    std::uint64_t dram_reads_{};
    std::uint64_t dram_wait_cycles_{};
    std::uint64_t cache_hits_{};
    std::uint64_t cache_misses_{};
    std::uint64_t cache_line_fills_{};

    [[nodiscard]] std::uint16_t read_capacitors(std::uint8_t address) const noexcept;
    void complete_cache_fill(std::uint8_t line_base) noexcept;
};

} // namespace dls
