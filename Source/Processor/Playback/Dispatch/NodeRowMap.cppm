export module SequenceTree.Processor:NodeRowMap;

import SequenceTree.Core;
import std;

/*
    NodeRowMap records which nodes the chord scheduler has already reached. It assigns consecutive
    rows even when node identifiers are far apart, so the scheduler can clear just the rows used
    for the last chord.
*/

class NodeRowMap
{
public:

    static constexpr int maxRows     = 1024;
    static constexpr int keyCapacity = maxRows * 2;
    static constexpr int emptyKey    = -1;

    NodeRowMap();

    void clear() noexcept [[clang::nonblocking]];

    [[nodiscard]] std::optional<int> find (NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<int> claim(NodeInfo::Id nodeId) noexcept       [[clang::nonblocking]];

    [[nodiscard]] int getRowCount() const noexcept { return rowCount; }

private:

    [[nodiscard]] std::size_t findSlot(int nodeKey) const noexcept;

    static constexpr std::uint32_t hashMultiplier = 2654435761u;

    std::vector<int> keys;
    std::vector<int> rowOfKey;
    std::vector<int> keyOfRow;

    int rowCount = 0;
};
