module;

#include <cstddef>
#include <cstdint>
#include <vector>

module SequenceTree.Processor;

NodeRowMap::NodeRowMap()
    : keys    (keyCapacity, emptyKey),
      rowOfKey(keyCapacity, 0),
      keyOfRow(maxRows, 0)
{
}

void NodeRowMap::clear() noexcept [[clang::nonblocking]]
{
    for (int row = 0; row < rowCount; ++row) {
        const auto slot = static_cast<std::size_t>(keyOfRow[static_cast<std::size_t>(row)]);

        keys[slot] = emptyKey;
    }

    rowCount = 0;
}

std::size_t NodeRowMap::findSlot(int nodeId) const noexcept
{
    std::size_t slot = (static_cast<std::uint32_t>(nodeId) * hashMultiplier) & (keyCapacity - 1);

    while (keys[slot] != emptyKey && keys[slot] != nodeId) {
        slot = (slot + 1) & (keyCapacity - 1);
    }

    return slot;
}

int NodeRowMap::find(int nodeId) const noexcept [[clang::nonblocking]]
{
    if (nodeId < 0) {
        return -1;
    }

    const std::size_t slot = findSlot(nodeId);

    return (keys[slot] == nodeId) ? rowOfKey[slot] : -1;
}

int NodeRowMap::claim(int nodeId) noexcept [[clang::nonblocking]]
{
    if (nodeId < 0) {
        return -1;
    }

    const std::size_t slot = findSlot(nodeId);

    if (keys[slot] == nodeId) {
        return rowOfKey[slot];
    }

    if (rowCount == maxRows) {
        return -1;
    }

    keys    [slot]  = nodeId;

    rowOfKey[slot] = rowCount;
    keyOfRow[static_cast<std::size_t>(rowCount)]  = static_cast<int>(slot);
    rowCount = rowCount + 1;

    return rowCount - 1;
}
