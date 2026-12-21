module SequenceTree.Core;

import "JuceKit/StandardMacros.h";
import std;

TraversalPool::TraversalPool(int capacity, int rowCapacity, int scriptSlotBase)
    : nodeStateRows(rowCapacity),
      slots        (static_cast<std::size_t>(capacity))
{
    assert(capacity > 0);

    globals.slot = scriptSlotBase;

    for (int owner = 0; owner < capacity; ++owner) {
        Slot& slot = slots[static_cast<std::size_t>(owner)];

        slot.entry.second.logic.childSelector.nodeState.bind(nodeStateRows, owner);

        slot.entry.second.logic.scriptSlot = scriptSlotBase + owner;
    }
}

void TraversalPool::erase(int runId) noexcept [[clang::nonblocking]]
{
    const std::optional<std::size_t> index = findSlotIndex(runId);

    if (! index.has_value()) {
        return;
    }

    Slot& slot = slots[*index];

    slot.entry.second.logic.childSelector.nodeState.clear();

    slot.active = false;
    --activeCount;
    ++epoch;
}

void TraversalPool::clear() noexcept [[clang::nonblocking]]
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

void TraversalPool::restoreFrom(const TraversalPool& source) noexcept [[clang::nonblocking]]
{
    if (this == &source || slots.size() != source.slots.size() || nodeStateRows.values.size() != source.nodeStateRows.values.size()) {
        return;
    }

    clear();

    activeCount        = source.activeCount;
    globals.generation = source.globals.generation;

    for (std::size_t index = 0; index < slots.size(); ++index) {
        const Slot& original = source.slots[index];

        if (!original.active) {
            continue;
        }

        Slot& slot = slots[index];

        TraversalLogic& logic = slot.entry.second.logic;

        slot.active               = true;
        slot.entry.first          = original.entry.first;
        slot.entry.second.runtime = original.entry.second.runtime;

        logic.script           = script;
        logic.sharedGlobals    = &globals;
        logic.scriptSafepoints = &scriptSafepoints;
        logic.reportHost       = reportHost;

        logic.restoreFrom(original.entry.second.logic);
    }
}

TraversalPool::Instance* TraversalPool::find(int runId) noexcept [[clang::nonblocking]]
{
    const std::optional<std::size_t> index = findSlotIndex(runId);

    if (! index.has_value()) {
        return nullptr;
    }

    return &slots[*index].entry.second;
}

const TraversalPool::Instance* TraversalPool::find(int runId) const noexcept [[clang::nonblocking]]
{
    const std::optional<std::size_t> index = findSlotIndex(runId);

    if (! index.has_value()) {
        return nullptr;
    }

    return &slots[*index].entry.second;
}

TraversalPool::Instance* TraversalPool::acquire(int runId, NodeInfo::Id rootId, const TraversalInfo::Settings& traversal) noexcept [[clang::nonblocking]]
{
    for (auto& slot : slots) {
        if (slot.active) {
            continue;
        }

        slot.active      = true;
        slot.entry.first = runId;

        slot.entry.second.logic.reset(rootId, traversal);
        slot.entry.second.logic.mode = mode;

        slot.entry.second.runtime = {};

        slot.entry.second.logic.previewVisitCount = previewVisitCount;
        slot.entry.second.logic.script            = script;
        slot.entry.second.logic.sharedGlobals     = &globals;
        slot.entry.second.logic.scriptSafepoints  = &scriptSafepoints;
        slot.entry.second.logic.reportHost        = reportHost;
        ++activeCount;
        ++epoch;

        return &slot.entry.second;
    }

    return nullptr;
}

bool TraversalPool::empty() const noexcept [[clang::nonblocking]]
{
    return activeCount == 0;
}

std::optional<int> TraversalPool::findRunFor(NodeInfo::Id rootId, const TraversalInfo::Key& key) const noexcept [[clang::nonblocking]]
{
    for (const auto& [runId, instance] : entries()) {
        if (instance.logic.rootId == rootId && instance.logic.traversal.key == key) {
            return runId;
        }
    }

    return std::nullopt;
}

bool TraversalPool::hasAllRegisteredRunsOnTree(const GraphSnapshot::Node& rootNode) const noexcept [[clang::nonblocking]]
{
    for (const TraversalInfo::Settings& registered : rootNode.traversals) {
        const std::optional<int> runId = findRunFor(rootNode.nodeID, registered.key);

        if (! runId.has_value()) {
            return false;
        }

        const Instance* const instance = find(*runId);

        if (instance == nullptr || !instance->logic.shouldTraverse()) {
            return false;
        }
    }

    return true;
}

int TraversalPool::nextRunId() noexcept [[clang::nonblocking]]
{
    return ++runIdCounter;
}

int TraversalPool::slotCount() const noexcept [[clang::nonblocking]]
{
    return static_cast<int>(slots.size());
}

std::optional<std::size_t> TraversalPool::findSlotIndex(int runId) const noexcept [[clang::nonblocking]]
{
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (slots[i].active && slots[i].entry.first == runId) {
            return i;
        }
    }

    return std::nullopt;
}

bool TraversalRuntime::isSpawned() const noexcept [[clang::nonblocking]]
{
    return asFlag || asCrossTree;
}
