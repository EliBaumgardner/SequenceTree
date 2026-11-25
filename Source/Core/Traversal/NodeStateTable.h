#pragma once

#include "NodeRowSlab.h"

#include <array>
#include <cstddef>

/*
    Everything one traversal remembers about the nodes it has passed through: for each node, how
    many times the walk has left it, its switch, sub-loop, modulator and trigger counts, which
    alternative is playing and which child it chose last. Those counts decide which children the
    traversal may take next, so each traversal keeps its own table and clears it when it restarts.

    The values sit in rows of a block of memory reserved before playback, a row per node and a
    column per kind of count, so reading and writing never allocates. The block belongs to the pool
    the traversal runs in and is shared by all its traversals, so one traversal can remember as
    many nodes as the pool has rows; a table used on its own keeps a smaller block of its own. A
    node never written reads as none or zero, writes made once every row is taken are dropped, and
    clearing the table gives its rows back. A table is never copied, since a copy would share the
    original's rows.

    TraversalLogic owns one. The built-in rule and scripts read it, and scripts can change it.
*/

class NodeStateTable
{
public:

    NodeStateTable() = default;
    NodeStateTable(const NodeStateTable&) = delete;

    NodeStateTable& operator=(const NodeStateTable&) = delete;

    void prepare ();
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

    [[nodiscard]] bool isPrepared() const noexcept { return rows != nullptr; }

    static constexpr int hostPlays      = -2;
    static constexpr int slotCount      = NodeRowSlab::slotCount;
    static constexpr int ownRowCapacity = 1024;

private:

    [[nodiscard]] bool isAddressable(int nodeId) const noexcept;

    NodeRowSlab ownRows;

    NodeRowSlab* rows = nullptr;

    int owner    = 0;
    int firstRow = NodeRowSlab::noRow;

    std::array<int, slotCount> outOfRangeSinks = NodeRowSlab::defaultRowValues;
};
