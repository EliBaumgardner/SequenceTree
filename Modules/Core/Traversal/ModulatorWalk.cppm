export module SequenceTree.Core:ModulatorWalk;

import SequenceTree.Standard;

import :ChildSelector;

/*
    ModulatorWalk follows a sequence of changes to the notes played by TraversalLogic. When the
    main traversal reaches a node with eligible modulators, ModulatorWalk chooses a starting
    modulator and tracks its position separately from the note being played.

    The modulator sequence can continue while the traversal visits descendants of the starting
    note. Leaving that part of the graph ends the sequence.
*/

export class ModulatorWalk
{
public:

    enum class Change;

    void activate(int rootId, int hostId);
    void deactivate ();
    void decide  (const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, TraversalMode mode, std::optional<int> scriptChoice) noexcept [[clang::nonblocking]];

    Change followMainWalk(const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, const GraphSnapshot::Node& enteredNode, bool isPrimaryRepeat) noexcept [[clang::nonblocking]];

    [[nodiscard]] int findActiveModulatorRoot(const GraphSnapshot::NodeMap& nodes, const ChildSelector& selector, int regularNodeId) const noexcept [[clang::nonblocking]];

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
