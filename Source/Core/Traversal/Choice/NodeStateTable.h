#pragma once

#include "NodeRowSlab.h"

#include <array>
#include <cstddef>
#include <limits>

/*
    NodeStateTable stores the visit counts and previous choices that determine which nodes one
    traversal may visit next. TraversalPool reserves the storage in a NodeRowSlab. Each traversal
    has a separate row for each node whose state it changes.

    If NodeStateTable cannot reserve another row, the table discards updates that need new rows.
    Until the table is cleared, NodeStateTable::get treats unrecorded counts as having reached
    their limits so loops can still end.
*/

class NodeStateTable
{
public:

    NodeStateTable() = default;
    NodeStateTable(const NodeStateTable&) = delete;

    NodeStateTable& operator=(const NodeStateTable&) = delete;

    void bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]];
    void clear () noexcept [[clang::nonblocking]];

    [[nodiscard]] int  get(NodeStateSlot slot, int nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int& ref(NodeStateSlot slot, int nodeId)       noexcept [[clang::nonblocking]];

    int  increment(NodeStateSlot slot, int nodeId)            noexcept [[clang::nonblocking]];
    void set      (NodeStateSlot slot, int nodeId, int value) noexcept [[clang::nonblocking]];

    static constexpr int defaultValue(NodeStateSlot slot) noexcept
    {
        return NodeRowSlab::defaultRowValues[static_cast<std::size_t>(slot)];
    }

    static constexpr int indexOf(NodeStateSlot slot, int row) noexcept
    {
        return row * slotCount + static_cast<int>(slot);
    }

    static constexpr int hostPlays         = -2;
    static constexpr int slotCount         = NodeRowSlab::slotCount;
    static constexpr int limitReachedCount = std::numeric_limits<int>::max() - 1;

    static constexpr std::array<int, slotCount> valuesWithoutRow = [] {
        const std::array countSlots { NodeStateSlot::Count, NodeStateSlot::SwitchCount, NodeStateSlot::SubRootCount, NodeStateSlot::ModulatorCount,
                                      NodeStateSlot::Trigger, NodeStateSlot::Chord, NodeStateSlot::CrossTree, NodeStateSlot::CrossTreeSwitch };

        std::array<int, slotCount> values = NodeRowSlab::defaultRowValues;

        for (const NodeStateSlot countSlot : countSlots) {
            values[static_cast<std::size_t>(countSlot)] = limitReachedCount;
        }

        return values;
    }();

private:

    [[nodiscard]] bool isAddressable(int nodeId) const noexcept;

    NodeRowSlab* rows = nullptr;

    int owner    = 0;
    int firstRow = NodeRowSlab::noRow;

    bool outOfRows = false;

    std::array<int, slotCount> outOfRangeSinks = NodeRowSlab::defaultRowValues;
};
