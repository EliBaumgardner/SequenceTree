module SequenceTree.Processor;

import std;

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

std::size_t NodeRowMap::findSlot(int nodeKey) const noexcept
{
    std::size_t slot = (static_cast<std::uint32_t>(nodeKey) * hashMultiplier) & (keyCapacity - 1);

    while (keys[slot] != emptyKey && keys[slot] != nodeKey) {
        slot = (slot + 1) & (keyCapacity - 1);
    }

    return slot;
}

std::optional<int> NodeRowMap::find(NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    const int nodeKey = std::to_underlying(nodeId);

    if (nodeKey < 0) {
        return std::nullopt;
    }

    const std::size_t slot = findSlot(nodeKey);

    if (keys[slot] != nodeKey) {
        return std::nullopt;
    }

    return rowOfKey[slot];
}

std::optional<int> NodeRowMap::claim(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    const int nodeKey = std::to_underlying(nodeId);

    if (nodeKey < 0) {
        return std::nullopt;
    }

    const std::size_t slot = findSlot(nodeKey);

    if (keys[slot] == nodeKey) {
        return rowOfKey[slot];
    }

    if (rowCount == maxRows) {
        return std::nullopt;
    }

    keys    [slot]  = nodeKey;

    rowOfKey[slot] = rowCount;
    keyOfRow[static_cast<std::size_t>(rowCount)]  = static_cast<int>(slot);
    rowCount = rowCount + 1;

    return rowCount - 1;
}
