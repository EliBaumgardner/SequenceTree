#pragma once

#include "NodeRowSlab.h"

#include <array>
#include <cstddef>
#include <limits>

/*
    Everything one traversal remembers about the nodes it has passed through: for each node, how
    many times the walk has left it, its switch, sub-loop, modulator and trigger counts, which
    alternative is playing and which child it chose last. Those counts decide which children the
    traversal may take next, so each traversal keeps its own table and clears it when it restarts.

    The values sit in rows of a block of memory sized when its pool is made, a row per node and a
    column per kind of count, so reading and writing never allocates. The block belongs to the pool
    the traversal runs in and is shared by all its traversals, so one traversal can remember as
    many nodes as the pool has rows. A node never written reads as none or zero, and clearing the
    table gives its rows back. Writes
    made once every row is taken are dropped, and from then until the table is cleared a count it
    holds no row for reads as having reached its limit, so a loop that counts still ends. A table
    is never copied, since a copy would share the original's rows.

    TraversalLogic owns one. The built-in rule and scripts read it, and scripts can change it.
*/

class NodeStateTable
{
public:

    NodeStateTable() = default;
    NodeStateTable(const NodeStateTable&) = delete;

    NodeStateTable& operator=(const NodeStateTable&) = delete;

    void bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]];
    void clear () noexcept [[clang::nonblocking]];

    int                increment(NodeStateSlot slot, int nodeId)            noexcept [[clang::nonblocking]];
    [[nodiscard]] int  get      (NodeStateSlot slot, int nodeId) const      noexcept [[clang::nonblocking]];
    [[nodiscard]] int& ref      (NodeStateSlot slot, int nodeId)            noexcept [[clang::nonblocking]];
    void               set      (NodeStateSlot slot, int nodeId, int value) noexcept [[clang::nonblocking]];

    [[nodiscard]] static constexpr int defaultValue(NodeStateSlot slot) noexcept
    {
        return NodeRowSlab::defaultRowValues[static_cast<std::size_t>(slot)];
    }

    [[nodiscard]] static constexpr int indexOf(NodeStateSlot slot, int row) noexcept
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
