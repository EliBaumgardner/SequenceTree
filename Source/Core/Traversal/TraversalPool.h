#pragma once

#include "TraversalLogic.h"

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

/*
    A container for the traversals that are running, with a fixed number of slots sized when it is
    made so a traversal can start during playback without allocating. Each traversal is filed under
    a run id, beside a record of whether a traversal flag or a jump from another tree started it,
    where it came from, and whether it is waiting to be removed. A counter that changes whenever a
    traversal starts or stops lets the session skip its work when nothing changed, and the pool
    keeps the script variables its traversals share. Its traversals also share one block of memory,
    sized when it is made, for what each remembers about the nodes it passes: a traversal's part is
    given back when it is removed or the pool is cleared, while one that has ended keeps it, since
    it can resume with its counts.

    TraversalSession owns two, one for playback and one for note preview.
*/

struct TraversalRuntime
{
    bool asFlag      = false;
    bool asCrossTree = false;

    int sourceNodeId = -1;
    int originRootId = -1;

    bool pendingRemoval = false;

    int repeatCount = 0;

    ScriptNote scriptNote;

    bool isSpawned() const noexcept [[clang::nonblocking]];
};

class TraversalPool
{
public:
    struct Instance;

    TraversalPool(int capacity, int rowCapacity, const TraversalRule& rule);

    auto entries() noexcept
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    auto entries() const noexcept
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    Instance*       find(int runId)       noexcept [[clang::nonblocking]];
    const Instance* find(int runId) const noexcept [[clang::nonblocking]];

    Instance* acquire(int runId, int rootId, const TraversalInfo::Settings& traversal) noexcept [[clang::nonblocking]];

    void erase(int runId) noexcept [[clang::nonblocking]];
    void clear()          noexcept [[clang::nonblocking]];

    bool empty() const noexcept [[clang::nonblocking]];

    int  findRunFor                (int rootId, const TraversalInfo::Key& key) const noexcept [[clang::nonblocking]];
    bool hasAllRegisteredRunsOnTree(const GraphSnapshot::Node& rootNode)       const noexcept [[clang::nonblocking]];

    int nextRunId() noexcept [[clang::nonblocking]];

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

    const RTScript* script = nullptr;

    ScriptGlobals  globals;
    ScriptRunStack scriptRuns;
    NodeRowSlab    nodeStateRows;

    int runIdCounter = 0;

private:
    int slotCount()          const noexcept [[clang::nonblocking]];
    int findSlotIndex(int runId) const noexcept [[clang::nonblocking]];

    std::vector<Slot> slots;

    int activeCount = 0;
};
