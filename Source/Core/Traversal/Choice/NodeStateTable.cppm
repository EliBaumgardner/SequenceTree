export module SequenceTree.Core:NodeStateTable;

import std;

import :EnumArray;
import :NodeInfo;
import :NodeRowSlab;

/*
    NodeStateTable stores the visit counts and previous choices that determine which nodes one
    traversal may visit next. TraversalPool reserves the storage in a NodeRowSlab. Each traversal
    has a separate row for each node whose state it changes.

    If NodeStateTable cannot reserve another row, the table discards updates that need new rows.
    Until the table is cleared, NodeStateTable::get gives limitReachedCount for a count that has
    no row, a number above every limit, so that a loop waiting on the count still ends. All
    traversals of a pool share its rows, so the rows can run out in a patch whose node count is far
    below NodeRowSlab::playbackRowCapacity; PlaybackWarnings tells the user when they do.

    A NodeStateWrite is one count written but not yet stored in the table, such as a count a
    script's look-ahead changed (ScriptRun::Trial).
*/

export struct NodeStateWrite
{
    NodeStateSlot slot = NodeStateSlot::Count;

    NodeInfo::Id nodeId {};

    int value = 0;
};

export struct NoVoiceChosen
{
};

export struct HostVoice
{
};

export using AlternativeVoice = std::variant<NoVoiceChosen, HostVoice, NodeInfo::Id>;

export class NodeStateTable
{
public:

    NodeStateTable() = default;
    NodeStateTable(const NodeStateTable&) = delete;

    NodeStateTable& operator=(const NodeStateTable&) = delete;

    void bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]];
    void clear      () noexcept [[clang::nonblocking]];
    void restoreFrom(const NodeStateTable& source) noexcept [[clang::nonblocking]];

    [[nodiscard]] int  get(NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int& ref(NodeStateSlot slot, NodeInfo::Id nodeId)       noexcept [[clang::nonblocking]];

    int  increment(NodeStateSlot slot, NodeInfo::Id nodeId)            noexcept [[clang::nonblocking]];
    void set      (NodeStateSlot slot, NodeInfo::Id nodeId, int value) noexcept [[clang::nonblocking]];

    [[nodiscard]] std::optional<NodeInfo::Id> getChoice(NodeChoiceSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] AlternativeVoice            getVoice (NodeInfo::Id hostId)                      const noexcept [[clang::nonblocking]];

    void setChoice(NodeChoiceSlot slot, NodeInfo::Id nodeId, std::optional<NodeInfo::Id> choice) noexcept [[clang::nonblocking]];
    void setVoice (NodeInfo::Id hostId, AlternativeVoice voice)                                  noexcept [[clang::nonblocking]];

    static constexpr int cellsPerRow       = NodeRowSlab::cellsPerRow;
    static constexpr int limitReachedCount = std::numeric_limits<int>::max() - 1;

private:

    [[nodiscard]] const int* findCell (std::size_t cell, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int*       claimCell(std::size_t cell, NodeInfo::Id nodeId)       noexcept [[clang::nonblocking]];

    [[nodiscard]] bool isAddressable(NodeInfo::Id nodeId) const noexcept;

    static constexpr std::size_t choiceCellStart = NodeRowSlab::countCellCount;
    static constexpr std::size_t voiceCell       = NodeRowSlab::countCellCount + NodeRowSlab::choiceCellCount;

    static constexpr int hostVoiceCell = -2;

    NodeRowSlab* rows = nullptr;

    int owner    = 0;
    int firstRow = NodeRowSlab::noRow;

    bool outOfRows = false;

    EnumArray<NodeStateSlot, int, NodeRowSlab::countCellCount> outOfRangeSinks {};
};
