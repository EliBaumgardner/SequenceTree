module;

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

export module SequenceTree.Core:TraversalPool;

import :TraversalLogic;

/*
    TraversalPool holds a fixed number of traversals so playback can start a walk without
    allocating memory. A run identifier distinguishes each walk, including walks started by a
    traversal flag or a jump from another tree.

    TraversalSession keeps separate pools for playback and note previews. Restoring a saved
    playback position copies the walks into the destination pool's own storage.
*/

export struct TraversalRuntime
{
    bool asFlag         = false;
    bool asCrossTree    = false;
    bool pendingRemoval = false;

    int sourceNodeId = -1;
    int originRootId = -1;
    int repeatCount  = 0;

    ScriptNote scriptNote;

    [[nodiscard]] bool isSpawned() const noexcept [[clang::nonblocking]];
};

export class TraversalPool
{
public:
    struct Instance;

    TraversalPool(int capacity, int rowCapacity, int scriptSlotBase = 0);

    void erase(int runId) noexcept [[clang::nonblocking]];
    void clear()          noexcept [[clang::nonblocking]];

    void restoreFrom(const TraversalPool& source) noexcept [[clang::nonblocking]];

    [[nodiscard]] auto entries() noexcept
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    [[nodiscard]] auto entries() const noexcept
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    [[nodiscard]] Instance*       find(int runId)       noexcept [[clang::nonblocking]];
    [[nodiscard]] const Instance* find(int runId) const noexcept [[clang::nonblocking]];

    [[nodiscard]] Instance* acquire(int runId, int rootId, const TraversalInfo::Settings& traversal) noexcept [[clang::nonblocking]];

    [[nodiscard]] bool empty() const noexcept [[clang::nonblocking]];
    [[nodiscard]] bool hasAllRegisteredRunsOnTree(const GraphSnapshot::Node& rootNode)       const noexcept [[clang::nonblocking]];

    [[nodiscard]] int  findRunFor                (int rootId, const TraversalInfo::Key& key) const noexcept [[clang::nonblocking]];

    [[nodiscard]] int nextRunId() noexcept [[clang::nonblocking]];

    struct Instance
    {
        TraversalLogic   logic;
        TraversalRuntime runtime;
    };

    using Entry = std::pair<int, Instance>;

    struct Slot
    {
        Entry entry;

        bool active = false;
    };

    std::uint64_t epoch = 0;

    TraversalMode mode = TraversalMode::Live;

    int previewVisitCount = 1;

    ScriptProgram* script     = nullptr;
    ScriptHost*    reportHost = nullptr;

    std::int64_t scriptSafepoints = 0;

    ScriptGlobals globals;
    NodeRowSlab   nodeStateRows;

    int runIdCounter = 0;

private:

    [[nodiscard]] int slotCount () const noexcept [[clang::nonblocking]];
    [[nodiscard]] int findSlotIndex(int runId) const noexcept [[clang::nonblocking]];

    std::vector<Slot> slots;

    int activeCount = 0;
};
