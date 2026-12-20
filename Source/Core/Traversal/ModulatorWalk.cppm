export module SequenceTree.Core:ModulatorWalk;

import std;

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

    struct ScriptChoice;

    void activate(NodeInfo::Id rootId, NodeInfo::Id hostId);
    void deactivate ();
    void decide  (const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, TraversalMode mode, std::optional<ScriptChoice> scriptChoice) noexcept [[clang::nonblocking]];

    Change followMainWalk(const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, const GraphSnapshot::Node& enteredNode, bool isPrimaryRepeat) noexcept [[clang::nonblocking]];

    [[nodiscard]] std::optional<NodeInfo::Id> findActiveModulatorRoot(const GraphSnapshot::NodeMap& nodes, const ChildSelector& selector, NodeInfo::Id regularNodeId) const noexcept [[clang::nonblocking]];

    [[nodiscard]] bool isActive() const noexcept [[clang::nonblocking]];

    bool step ();
    bool tickRepeat(int repeatLimit);

    struct ModulatorGate
    {
        std::optional<NodeInfo::Id> activeRootId {};
        std::optional<NodeInfo::Id> hostId {};

        int repeatCount = 0;
    };

    struct ScriptChoice
    {
        std::optional<NodeInfo::Id> nodeId {};
    };

    enum class Change { None, Started, Stopped, Advanced, Restarted };

    Walker        walker;
    ModulatorGate gate;

    std::optional<NodeInfo::Id> decidedTarget {};

    bool decidedRestart = false;

private:

    [[nodiscard]] const GraphSnapshot::Node* eligibleModulatorRoot(const GraphSnapshot::NodeMap& nodes, const TraversalInfo::Key& traversalKey, const GraphSnapshot::Connection& connection, int hostCount) const;

    static bool isDescendantOf(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id nodeId, std::optional<NodeInfo::Id> ancestorId);

    static constexpr int maximumAncestorSteps = 10000;
};
