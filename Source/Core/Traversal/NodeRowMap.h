#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

/*
    A set of node ids reserved before playback, so adding to it never allocates while audio plays.
    TraversalDispatcher uses it to remember which nodes one chord has reached.

    Each member has a row number: the first id added is row 0, the next new id is row 1, and so on,
    up to 1024 rows. An id already in the set keeps its row, nothing more is added once all 1024
    rows are taken, and emptying the set starts the numbering again from row 0.
*/

class NodeRowMap
{
public:

    static constexpr int maxRows     = 1024;
    static constexpr int keyCapacity = maxRows * 2;
    static constexpr int emptyKey    = -1;

    void prepare();
    void clear  () noexcept [[clang::nonblocking]];

    [[nodiscard]] int  find    (int nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int  claim   (int nodeId) noexcept [[clang::nonblocking]];
    [[nodiscard]] bool contains(int nodeId) const noexcept { return find(nodeId) >= 0; }

    [[nodiscard]] int  getRowCount() const noexcept { return rowCount; }
    [[nodiscard]] bool isPrepared () const noexcept { return !keys.empty(); }

private:

    [[nodiscard]] std::size_t findSlot(int nodeId) const noexcept;

    static constexpr std::uint32_t hashMultiplier = 2654435761u;

    std::vector<int> keys;
    std::vector<int> rowOfKey;
    std::vector<int> keyOfRow;

    int rowCount = 0;
};
