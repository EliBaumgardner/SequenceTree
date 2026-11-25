#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

/*
    The memory the traversals of one pool share for what they remember about nodes: a row of counts
    for each node a traversal has written to, taken from a block reserved before playback, so
    handing rows out and taking them back never allocates while audio plays. A row is found by the
    traversal that holds it and the node it belongs to, so any node id works and one traversal can
    hold as many nodes as the block has rows. Each traversal's rows are chained together, so all of
    them go back at once when it is removed, and a row handed out again starts from the defaults.
    Once every row is taken, nothing more is handed out.

    TraversalPool owns one, sizes it before playback and binds each of its NodeStateTables to it;
    they read and write through it on the audio thread.
*/

enum class NodeStateSlot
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

[[nodiscard]] constexpr int defaultNodeStateSlotValue(NodeStateSlot slot) noexcept
{
    switch (slot) {
        case NodeStateSlot::ActiveAlternative:
        case NodeStateSlot::LastNode:
        case NodeStateSlot::SwitchCandidate:
            return -1;

        case NodeStateSlot::Count:
        case NodeStateSlot::SwitchCount:
        case NodeStateSlot::SubRootCount:
        case NodeStateSlot::ModulatorCount:
        case NodeStateSlot::Trigger:
        case NodeStateSlot::Chord:
        case NodeStateSlot::CrossTree:
        case NodeStateSlot::CrossTreeSwitch:
        case NodeStateSlot::Total:
            return 0;
    }

    return 0;
}

class NodeRowSlab
{
public:

    void prepare(int capacity);
    void release(int owner, int firstRow) noexcept [[clang::nonblocking]];
    void resetAll ()                      noexcept [[clang::nonblocking]];

    [[nodiscard]] int find (int owner, int nodeId) const          noexcept [[clang::nonblocking]];
    [[nodiscard]] int claim(int owner, int nodeId, int& firstRow) noexcept [[clang::nonblocking]];

    static constexpr int slotCount           = static_cast<int>(NodeStateSlot::Total);
    static constexpr int bucketsPerRow       = 2;
    static constexpr int noRow               = -1;
    static constexpr int playbackRowCapacity = 32768;
    static constexpr int previewRowCapacity  = 4096;

    static constexpr std::array<int, slotCount> defaultRowValues = [] {
        std::array<int, slotCount> defaults {};
        for (int slot = 0; slot < slotCount; ++slot) {
            const std::size_t   slotIndex = static_cast<std::size_t>(slot);
            const NodeStateSlot slotKind  = static_cast<NodeStateSlot>(slot);

            defaults[slotIndex] = defaultNodeStateSlotValue(slotKind);
        }
        return defaults;
    }();

    std::vector<int> values;

    int rowsInUse = 0;

private:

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
