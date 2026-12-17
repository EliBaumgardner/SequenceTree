module;

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <vector>

module SequenceTree.Core;

void NodeStateTable::bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]]
{
    rows            = &sharedRows;
    owner           = rowOwner;
    firstRow        = NodeRowSlab::noRow;
    outOfRangeSinks = NodeRowSlab::defaultRowValues;
    outOfRows       = false;
}

void NodeStateTable::clear() noexcept [[clang::nonblocking]]
{
    if (rows == nullptr) {
        return;
    }

    rows->release(owner, firstRow);

    firstRow        = NodeRowSlab::noRow;
    outOfRangeSinks = NodeRowSlab::defaultRowValues;
    outOfRows       = false;
}

void NodeStateTable::restoreFrom(const NodeStateTable& source) noexcept [[clang::nonblocking]]
{
    int sourceRow = source.firstRow;

    if (this == &source || rows == nullptr || source.rows == nullptr) {
        return;
    }

    clear();

    outOfRows       = source.outOfRows;
    outOfRangeSinks = source.outOfRangeSinks;

    while (sourceRow != NodeRowSlab::noRow) {
        const std::size_t index = static_cast<std::size_t>(sourceRow);

        const int nodeId = source.rows->nodeOfRow[index];
        const int row    = rows->claim(owner, nodeId, firstRow);

        if (row == NodeRowSlab::noRow) {
            outOfRows = true;

            return;
        }

        const auto* from = source.rows->values.data() + index * slotCount;

        auto* to = rows->values.data() + static_cast<std::size_t>(row) * slotCount;

        std::copy_n(from, slotCount, to);

        sourceRow = source.rows->nextRow[index];
    }
}

int NodeStateTable::get(NodeStateSlot slot, int nodeId) const noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return NodeRowSlab::defaultRowValues[slot];
    }

    const int row = rows->find(owner, nodeId);

    if (row < 0 && outOfRows) {
        return valuesWithoutRow[slot];
    }

    if (row < 0) {
        return NodeRowSlab::defaultRowValues[slot];
    }

    return rows->values[indexOf(slot, row)];
}

int& NodeStateTable::ref(NodeStateSlot slot, int nodeId) noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        outOfRangeSinks[slot] = NodeRowSlab::defaultRowValues[slot];

        return outOfRangeSinks[slot];
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row < 0) {
        outOfRows             = true;
        outOfRangeSinks[slot] = valuesWithoutRow[slot];

        return outOfRangeSinks[slot];
    }

    return rows->values[indexOf(slot, row)];
}

int NodeStateTable::increment(NodeStateSlot slot, int nodeId) noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return NodeRowSlab::defaultRowValues[slot];
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row < 0) {
        outOfRows = true;

        return valuesWithoutRow[slot];
    }

    int& count = rows->values[indexOf(slot, row)];

    if (count < std::numeric_limits<int>::max()) {
        ++count;
    }

    return count;
}

void NodeStateTable::set(NodeStateSlot slot, int nodeId, int value) noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return;
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row < 0) {
        outOfRows = true;

        return;
    }

    rows->values[indexOf(slot, row)] = value;
}

bool NodeStateTable::isAddressable(int nodeId) const noexcept
{
    if (rows == nullptr) {
        return false;
    }

    const bool inRange = nodeId >= 0;

    assert(inRange && "node id is negative");

    return inRange;
}
