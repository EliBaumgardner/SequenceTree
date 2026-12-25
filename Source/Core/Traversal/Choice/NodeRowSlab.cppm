export module SequenceTree.Core:NodeRowSlab;

import std;

import :NodeInfo;

/*
    NodeRowSlab reserves space for voices to remember branch choices and repeat counts during
    playback. Each voice takes a row only when it needs to record a choice or count at a node.
    Releasing one voice's rows makes them available to others without erasing their history.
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
    Total
};

export enum class NodeChoiceSlot
{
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

    [[nodiscard]] int find (int owner, NodeInfo::Id nodeId) const          noexcept [[clang::nonblocking]];
    [[nodiscard]] int claim(int owner, NodeInfo::Id nodeId, int& firstRow) noexcept [[clang::nonblocking]];

    static constexpr int countCellCount  = static_cast<int>(NodeStateSlot::Total);
    static constexpr int choiceCellCount = static_cast<int>(NodeChoiceSlot::Total);
    static constexpr int voiceCellCount  = 1;
    static constexpr int cellsPerRow     = countCellCount + choiceCellCount + voiceCellCount;

    static constexpr int bucketsPerRow       = 2;
    static constexpr int noRow               = -1;
    static constexpr int emptyNodeCell       = -1;
    static constexpr int playbackRowCapacity = 32768;
    static constexpr int previewRowCapacity  = 4096;

    static constexpr auto defaultRowValues = [] {
        std::array<int, cellsPerRow> defaults {};

        std::fill(defaults.begin() + countCellCount, defaults.end(), emptyNodeCell);

        return defaults;
    }();

    std::vector<int> values;

    int rowsInUse = 0;

    bool ranOut = false;

private:

    friend class NodeStateTable;

    [[nodiscard]] std::size_t findBucket(int owner, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];

    void eraseBucket(std::size_t bucket) noexcept [[clang::nonblocking]];

    static constexpr std::uint64_t keyHashMultiplier = 0x9E3779B97F4A7C15ull;

    static constexpr int ownerKeyShift = 32;
    static constexpr int keyBits       = 64;

    std::vector<int> rowOfBucket;
    std::vector<int> ownerOfRow;
    std::vector<int> nextRow;

    std::vector<NodeInfo::Id> nodeOfRow;

    std::size_t bucketMask = 0;

    int bucketShift  = 0;
    int firstFreeRow = noRow;
};
