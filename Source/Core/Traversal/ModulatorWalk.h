#pragma once

#include "ChildSelector.h"

#include <optional>

/*
    The modulator walk that runs under a traversal's note walk. When the note walk reaches a node
    with modulator roots below it, one of them is picked by count limit and probability, as children
    are, and the modulator walk starts there and steps through the modulator nodes while the note
    walk stays on that host node or below it; leaving them ends it. It steps each time the note walk
    moves on below the host and, when its arrow is not synced, each time the note walk comes back to
    the host, and it waits out the repeat value of the modulator node it is on. It decides its next
    node ahead of time, from a script when one chooses, and reports whether a step started, stopped,
    advanced or restarted the walk.

    TraversalLogic owns one per traversal and uses that traversal's ChildSelector for the counts.
*/

class ModulatorWalk
{
public:

    enum class Change;

    void activate(int rootId, int hostId);
    void deactivate ();
    void decide  (const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, TraversalMode mode, std::optional<int> scriptChoice) noexcept [[clang::nonblocking]];

    Change followMainWalk(const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, const GraphSnapshot::Node& enteredNode, bool isPrimaryRepeat) noexcept [[clang::nonblocking]];

    [[nodiscard]] int findActiveModulatorRoot(const GraphSnapshot::NodeMap& nodes, const ChildSelector& selector, int regularNodeId) const;

    [[nodiscard]] bool isActive() const noexcept [[clang::nonblocking]];

    bool step ();
    bool tickRepeat(int repeatLimit);

    struct ModulatorGate
    {
        int activeRootId = -1;
        int hostId       = -1;
        int repeatCount  = 0;
    };

    enum class Change { None, Started, Stopped, Advanced, Restarted };

    Walker        walker;
    ModulatorGate gate;

    int decidedTarget = -1;

    bool decidedRestart = false;

private:

    [[nodiscard]] const GraphSnapshot::Node* eligibleModulatorRoot(const GraphSnapshot::NodeMap& nodes, const TraversalInfo::Key& traversalKey, const GraphSnapshot::Connection& connection, int hostCount) const;

    static bool isDescendantOf(const GraphSnapshot::NodeMap& nodes, int nodeId, int ancestorId);

    static constexpr int maximumAncestorSteps = 10000;
};
