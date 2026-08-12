#include "dls/netlist.hpp"

#include "dls/project.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace dls {
namespace {

struct ResolvedEndpoint {
    int bit_count{};
    EndpointRole role{EndpointRole::Sink};
};

const PinDescription* find_pin(const std::vector<PinDescription>& pins, int id) {
    for (const auto& pin : pins) if (pin.id == id) return &pin;
    return nullptr;
}

ResolvedEndpoint resolve_endpoint(const ChipLibrary& library, const ChipDescription& chip, PinAddress address) {
    if (address.pin_id == 0) {
        if (const auto* pin = find_pin(chip.input_pins, address.pin_owner_id)) return {pin->bit_count, EndpointRole::Driver};
        if (const auto* pin = find_pin(chip.output_pins, address.pin_owner_id)) return {pin->bit_count, EndpointRole::Sink};
    }

    const SubChipDescription* instance{};
    for (const auto& subchip : chip.subchips) {
        if (subchip.id == address.pin_owner_id) {
            instance = &subchip;
            break;
        }
    }
    if (!instance) throw std::runtime_error("unresolved pin owner " + std::to_string(address.pin_owner_id));

    const ChipDescription* type = library.find(instance->name);
    std::optional<ChipDescription> builtin;
    if (!type) {
        builtin = builtin_description(instance->name);
        if (builtin) type = &*builtin;
    }
    if (!type) throw std::runtime_error("unknown chip type '" + instance->name + "'");

    if (const auto* pin = find_pin(type->input_pins, address.pin_id)) return {pin->bit_count, EndpointRole::Sink};
    if (const auto* pin = find_pin(type->output_pins, address.pin_id)) return {pin->bit_count, EndpointRole::Driver};
    throw std::runtime_error("unresolved pin " + std::to_string(address.pin_id) + " on '" + instance->name + "'");
}

class DisjointSet {
public:
    explicit DisjointSet(std::size_t count) : parent_(count), rank_(count) {
        std::iota(parent_.begin(), parent_.end(), std::size_t{0});
    }

    std::size_t find(std::size_t value) {
        if (parent_[value] != value) parent_[value] = find(parent_[value]);
        return parent_[value];
    }

    void unite(std::size_t lhs, std::size_t rhs) {
        lhs = find(lhs);
        rhs = find(rhs);
        if (lhs == rhs) return;
        if (rank_[lhs] < rank_[rhs]) std::swap(lhs, rhs);
        parent_[rhs] = lhs;
        if (rank_[lhs] == rank_[rhs]) ++rank_[lhs];
    }

private:
    std::vector<std::size_t> parent_;
    std::vector<unsigned char> rank_;
};

} // namespace

std::size_t NetDescription::driver_count() const noexcept {
    return static_cast<std::size_t>(std::count_if(endpoints.begin(), endpoints.end(), [](const auto& endpoint) {
        return endpoint.role == EndpointRole::Driver;
    }));
}

std::size_t NetDescription::sink_count() const noexcept {
    return endpoints.size() - driver_count();
}

Netlist Netlist::compile(const ChipLibrary& library, const ChipDescription& chip) {
    Netlist out;
    if (chip.wires.empty()) return out;

    std::vector<PinAddress> addresses;
    std::unordered_map<PinAddress, std::size_t, PinAddressHash> indices;
    auto intern = [&](PinAddress address) {
        if (const auto it = indices.find(address); it != indices.end()) return it->second;
        const auto index = addresses.size();
        addresses.push_back(address);
        indices.emplace(address, index);
        return index;
    };

    for (const auto& wire : chip.wires) {
        intern(wire.source);
        intern(wire.target);
    }

    DisjointSet sets(addresses.size());
    for (const auto& wire : chip.wires) sets.unite(indices.at(wire.source), indices.at(wire.target));
    // DLS can attach a branch to a segment of an existing wire. The saved branch still
    // has its own endpoints, but ConnectedWireIndex is the authoritative statement that
    // both graphical wires are one electrical net.
    for (std::size_t i = 0; i < chip.wires.size(); ++i) {
        const auto connected = chip.wires[i].connected_wire_index;
        if (connected < 0) continue;
        if (connected >= static_cast<int>(chip.wires.size()))
            throw std::runtime_error("wire " + std::to_string(i) + " in '" + chip.name + "' has out-of-range ConnectedWireIndex");
        if (connected == static_cast<int>(i))
            throw std::runtime_error("wire " + std::to_string(i) + " in '" + chip.name + "' connects to itself");
        sets.unite(indices.at(chip.wires[i].source), indices.at(chip.wires[static_cast<std::size_t>(connected)].source));
    }

    std::unordered_map<std::size_t, std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < addresses.size(); ++i) groups[sets.find(i)].push_back(i);

    std::vector<std::vector<std::size_t>> ordered;
    ordered.reserve(groups.size());
    for (auto& [_, group] : groups) {
        std::sort(group.begin(), group.end(), [&](std::size_t lhs, std::size_t rhs) {
            const auto a = addresses[lhs];
            const auto b = addresses[rhs];
            return std::tie(a.pin_owner_id, a.pin_id) < std::tie(b.pin_owner_id, b.pin_id);
        });
        ordered.push_back(std::move(group));
    }
    std::sort(ordered.begin(), ordered.end(), [&](const auto& lhs, const auto& rhs) {
        const auto a = addresses[lhs.front()];
        const auto b = addresses[rhs.front()];
        return std::tie(a.pin_owner_id, a.pin_id) < std::tie(b.pin_owner_id, b.pin_id);
    });

    for (const auto& group : ordered) {
        NetDescription net;
        net.id = out.nets_.size();
        int width{};
        for (const auto index : group) {
            const auto address = addresses[index];
            const auto resolved = resolve_endpoint(library, chip, address);
            if (width == 0) width = resolved.bit_count;
            if (width != resolved.bit_count) {
                throw std::runtime_error("net in '" + chip.name + "' connects different bit widths");
            }
            net.endpoints.push_back({address, resolved.role, resolved.bit_count});
        }
        net.bit_count = width;
        for (const auto& endpoint : net.endpoints) out.endpoint_to_net_.emplace(endpoint.address, net.id);
        out.nets_.push_back(std::move(net));
    }

    return out;
}

std::optional<std::size_t> Netlist::net_for(PinAddress address) const noexcept {
    const auto it = endpoint_to_net_.find(address);
    if (it == endpoint_to_net_.end()) return std::nullopt;
    return it->second;
}

const NetDescription* Netlist::find(PinAddress address) const noexcept {
    const auto id = net_for(address);
    return id ? &nets_[*id] : nullptr;
}

} // namespace dls
