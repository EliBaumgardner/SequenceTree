module;

#include <cstddef>
#include <cstdint>
#include <vector>

export module SequenceTree.Core:NodeRowSlab;

import :EnumArray;

/*
    NodeRowSlab reserves storage for the node counts of all traversals in one TraversalPool. Each
    row belongs to one traversal and one node. NodeStateTable requests a row the first time that
    traversal updates a count for the node.

    Removing a traversal returns its rows for reuse. The pool can start another traversal without
    allocating memory on the audio thread.
*/

export enum class NodeStateSlot
{
    Count,
    SwitchCount,
    SubRootCount,
    ModulatorCount,
    Trigger,
    Chord,
    CrossTree,
    CrossTreeSwitch,
    ActiveAlternative,
    LastNode,
    SwitchCandidate,
    Total
};

export class NodeStateTable;

export class NodeRowSlab
{
public:

    explicit NodeRowSlab(int capacity);
    void release(int owner, int firstRow) noexcept [[clang::nonblocking]];
    void resetAll ()                      noexcept [[clang::nonblocking]];

    [[nodiscard]] int find (int owner, int nodeId) const          noexcept [[clang::nonblocking]];
    [[nodiscard]] int claim(int owner, int nodeId, int& firstRow) noexcept [[clang::nonblocking]];

    static constexpr int slotCount           = static_cast<int>(NodeStateSlot::Total);

    static constexpr int bucketsPerRow       = 2;
    static constexpr int noRow               = -1;
    static constexpr int playbackRowCapacity = 32768;
    static constexpr int previewRowCapacity  = 4096;

    static constexpr auto defaultRowValues = [] {
        const int noNode = -1;

        EnumArray<NodeStateSlot, int, slotCount> defaults {};

        defaults[NodeStateSlot::ActiveAlternative] = noNode;
        defaults[NodeStateSlot::LastNode]          = noNode;
        defaults[NodeStateSlot::SwitchCandidate]   = noNode;

        return defaults;
    }();

    std::vector<int> values;

    int rowsInUse = 0;

private:

    friend class NodeStateTable;

    [[nodiscard]] std::size_t findBucket(int owner, int nodeId) const noexcept [[clang::nonblocking]];

    void eraseBucket(std::size_t bucket) noexcept [[clang::nonblocking]];

    static constexpr std::uint64_t keyHashMultiplier = 0x9E3779B97F4A7C15ull;

    static constexpr int ownerKeyShift = 32;
    static constexpr int keyBits       = 64;

    std::vector<int> rowOfBucket;
    std::vector<int> ownerOfRow;
    std::vector<int> nodeOfRow;
    std::vector<int> nextRow;

    std::size_t bucketMask = 0;

    int bucketShift  = 0;
    int firstFreeRow = noRow;
};
