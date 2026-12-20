export module SequenceTree.Processor:NodeRowMap;

import SequenceTree.Core;
import std;

/*
    NodeRowMap lets ChordScheduler record which nodes a chord has already reached.
    NodeRowMap::claim gives the same row number to repeated visits to one node until the map is
    cleared. A full map refuses new identifiers so the audio thread never needs to grow the
    storage.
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
