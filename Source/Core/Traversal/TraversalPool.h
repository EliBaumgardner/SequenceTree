#pragma once

#include "TraversalLogic.h"

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

/*
    A container for the traversals that are running, with a fixed number of slots reserved before
    playback so a traversal can start during playback without allocating. Each traversal is filed
    under a run id, beside a record of whether a traversal flag or a jump from another tree started
    it, where it came from, and whether it is waiting to be removed. A counter that changes whenever
    a traversal starts or stops lets the session skip its work when nothing changed, and the pool
    keeps the script variables its traversals share. Its traversals also share one block of memory,
    sized before playback, for what each remembers about the nodes it passes: a traversal's part is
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

    bool isSpawned() const { return asFlag || asCrossTree; }
};

class TraversalPool
{
public:
    struct Instance;

    void prepare(int capacity, int rowCapacity, const TraversalRule& rule)
    {
        if (slotCount() != capacity) {
            const std::size_t slotTotal = static_cast<std::size_t>(capacity);

            slots = std::vector<Slot>(slotTotal);

            activeCount = 0;
            ++epoch;
        }

        nodeStateRows.prepare(rowCapacity);

        for (int owner = 0; owner < capacity; ++owner) {
            Slot& slot = slots[static_cast<std::size_t>(owner)];

            slot.entry.second.logic.childSelector.nodeState.bind(nodeStateRows, owner);

            slot.entry.second.logic.childSelector.rule = &rule;
        }
    }

    auto entries()
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    auto entries() const
    {
        return slots | std::views::filter(&Slot::active) | std::views::transform(&Slot::entry);
    }

    Instance* find(int runId)
    {
        const int index = findSlotIndex(runId);

        if (index == -1) {
            return nullptr;
        }

        return &slots[static_cast<std::size_t>(index)].entry.second;
    }

    const Instance* find(int runId) const
    {
        const int index = findSlotIndex(runId);

        if (index == -1) {
            return nullptr;
        }

        return &slots[static_cast<std::size_t>(index)].entry.second;
    }

    Instance* acquire(int runId, int rootId, const TraversalInfo::Settings& traversal)
    {
        for (auto& slot : slots) {
            if (slot.active) {
                continue;
            }

            slot.active      = true;
            slot.entry.first = runId;

            slot.entry.second.logic.reset(rootId, traversal);
            slot.entry.second.logic.mode              = mode;

            slot.entry.second.runtime = {};

            slot.entry.second.logic.previewVisitCount = previewVisitCount;
            slot.entry.second.logic.script            = script;
            slot.entry.second.logic.sharedGlobals     = &globals;
            slot.entry.second.logic.scriptRuns        = &scriptRuns;
            ++activeCount;
            ++epoch;

            return &slot.entry.second;
        }

        return nullptr;
    }

    void erase(int runId)
    {
        const int index = findSlotIndex(runId);

        if (index == -1) {
            return;
        }

        Slot& slot = slots[static_cast<std::size_t>(index)];

        slot.entry.second.logic.childSelector.nodeState.clear();

        slot.active = false;
        --activeCount;
        ++epoch;
    }

    void clear()
    {
        nodeStateRows.resetAll();

        for (int owner = 0; owner < slotCount(); ++owner) {
            Slot& slot = slots[static_cast<std::size_t>(owner)];

            slot.active = false;

            slot.entry.second.logic.childSelector.nodeState.bind(nodeStateRows, owner);
        }

        activeCount        = 0;
        globals.generation = 0;
        ++epoch;
    }

    constexpr bool empty() const
    {
        return activeCount == 0;
    }

    int findRunFor(int rootId, const TraversalInfo::Key& key) const
    {
        for (const auto& [runId, instance] : entries()) {
            if (instance.logic.rootId == rootId && instance.logic.traversal.key == key) {
                return runId;
            }
        }

        return -1;
    }

    bool hasAllRegisteredRunsOnTree(const GraphSnapshot::Node& rootNode) const
    {
        for (const TraversalInfo::Settings& registered : rootNode.traversals) {
            const int runId = findRunFor(rootNode.nodeID, registered.key);

            if (runId == -1) {
                return false;
            }

            const Instance* const instance = find(runId);

            if (instance == nullptr || !instance->logic.shouldTraverse()) {
                return false;
            }
        }

        return true;
    }

    int nextRunId() { return ++runIdCounter; }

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
    constexpr int slotCount() const
    {
        return static_cast<int>(slots.size());
    }

    int findSlotIndex(int runId) const
    {
        for (std::size_t i = 0; i < slots.size(); ++i) {
            if (slots[i].active && slots[i].entry.first == runId) {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

    std::vector<Slot> slots;

    int activeCount = 0;
};
