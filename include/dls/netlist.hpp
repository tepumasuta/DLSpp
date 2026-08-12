#pragma once

#include "dls/model.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace dls {

class ChipLibrary;

enum class EndpointRole : std::uint8_t {
    Driver,
    Sink,
};

struct NetEndpoint {
    PinAddress address{};
    EndpointRole role{EndpointRole::Sink};
    int bit_count{1};
};

struct NetDescription {
    std::size_t id{};
    int bit_count{1};
    std::vector<NetEndpoint> endpoints;

    [[nodiscard]] std::size_t driver_count() const noexcept;
    [[nodiscard]] std::size_t sink_count() const noexcept;
};

class Netlist {
public:
    [[nodiscard]] static Netlist compile(const ChipLibrary& library, const ChipDescription& chip);

    [[nodiscard]] std::span<const NetDescription> nets() const noexcept { return nets_; }
    [[nodiscard]] std::optional<std::size_t> net_for(PinAddress address) const noexcept;
    [[nodiscard]] const NetDescription* find(PinAddress address) const noexcept;

private:
    std::vector<NetDescription> nets_;
    std::unordered_map<PinAddress, std::size_t, PinAddressHash> endpoint_to_net_;
};

} // namespace dls
