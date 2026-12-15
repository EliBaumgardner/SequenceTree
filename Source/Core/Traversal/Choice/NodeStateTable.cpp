#include "NodeStateTable.h"

#include <cassert>
#include <limits>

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

int NodeStateTable::get(NodeStateSlot slot, int nodeId) const noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return defaultValue(slot);
    }

    const int row = rows->find(owner, nodeId);

    if (row < 0 && outOfRows) {
        return valuesWithoutRow[static_cast<std::size_t>(slot)];
    }

    if (row < 0) {
        return defaultValue(slot);
    }

    return rows->values[static_cast<std::size_t>(indexOf(slot, row))];
}

int& NodeStateTable::ref(NodeStateSlot slot, int nodeId) noexcept [[clang::nonblocking]]
{
    const auto slotIndex = static_cast<std::size_t>(slot);

    if (!isAddressable(nodeId)) {
        outOfRangeSinks[slotIndex] = defaultValue(slot);

        return outOfRangeSinks[slotIndex];
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row < 0) {
        outOfRows = true;

        outOfRangeSinks[slotIndex] = valuesWithoutRow[slotIndex];

        return outOfRangeSinks[slotIndex];
    }

    return rows->values[static_cast<std::size_t>(indexOf(slot, row))];
}

int NodeStateTable::increment(NodeStateSlot slot, int nodeId) noexcept [[clang::nonblocking]]
{
    const auto slotIndex = static_cast<std::size_t>(slot);

    if (!isAddressable(nodeId)) {
        return defaultValue(slot);
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row < 0) {
        outOfRows = true;

        return valuesWithoutRow[slotIndex];
    }

    int& count = rows->values[static_cast<std::size_t>(indexOf(slot, row))];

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

    rows->values[static_cast<std::size_t>(indexOf(slot, row))] = value;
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
