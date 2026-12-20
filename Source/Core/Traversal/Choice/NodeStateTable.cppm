export module SequenceTree.Core:NodeStateTable;

import std;

import :EnumArray;
import :NodeRowSlab;

/*
    NodeStateTable stores the visit counts and previous choices that determine which nodes one
    traversal may visit next. TraversalPool reserves the storage in a NodeRowSlab. Each traversal
    has a separate row for each node whose state it changes.

    If NodeStateTable cannot reserve another row, the table discards updates that need new rows.
    Until the table is cleared, NodeStateTable::get treats unrecorded counts as having reached
    their limits so loops can still end.

    A NodeStateWrite is one count written but not yet stored in the table, such as a count a
    script's look-ahead changed (ScriptRun::Trial).
*/

export struct NodeStateWrite
{
    NodeStateSlot slot = NodeStateSlot::Count;

    int nodeId = -1;
    int value  = 0;
};

export class NodeStateTable
{
public:

    NodeStateTable() = default;
    NodeStateTable(const NodeStateTable&) = delete;

    NodeStateTable& operator=(const NodeStateTable&) = delete;

    void bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]];
    void clear      () noexcept [[clang::nonblocking]];
    void restoreFrom(const NodeStateTable& source) noexcept [[clang::nonblocking]];

    [[nodiscard]] int  get(NodeStateSlot slot, int nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int& ref(NodeStateSlot slot, int nodeId)       noexcept [[clang::nonblocking]];

    int  increment(NodeStateSlot slot, int nodeId)            noexcept [[clang::nonblocking]];
    void set      (NodeStateSlot slot, int nodeId, int value) noexcept [[clang::nonblocking]];

    static constexpr std::size_t indexOf(NodeStateSlot slot, int row) noexcept
    {
        const std::size_t rowStart  = static_cast<std::size_t>(row) * slotCount;
        const std::size_t slotIndex = static_cast<std::size_t>(slot);

        return rowStart + slotIndex;
    }

    static constexpr int hostPlays         = -2;
    static constexpr int slotCount         = NodeRowSlab::slotCount;
    static constexpr int limitReachedCount = std::numeric_limits<int>::max() - 1;

    static constexpr auto valuesWithoutRow = [] {
        const std::array countSlots { NodeStateSlot::Count, NodeStateSlot::SwitchCount, NodeStateSlot::SubRootCount, NodeStateSlot::ModulatorCount,
                                      NodeStateSlot::Trigger, NodeStateSlot::Chord, NodeStateSlot::CrossTree, NodeStateSlot::CrossTreeSwitch };

        auto values = NodeRowSlab::defaultRowValues;

        for (const NodeStateSlot countSlot : countSlots) {
            values[countSlot] = limitReachedCount;
        }

        return values;
    }();

private:

    [[nodiscard]] bool isAddressable(int nodeId) const noexcept;

    NodeRowSlab* rows = nullptr;

    int owner    = 0;
    int firstRow = NodeRowSlab::noRow;

    bool outOfRows = false;

    EnumArray<NodeStateSlot, int, slotCount> outOfRangeSinks = NodeRowSlab::defaultRowValues;
};
