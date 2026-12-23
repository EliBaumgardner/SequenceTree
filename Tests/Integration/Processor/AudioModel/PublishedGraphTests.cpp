import "Libraries/JuceProcessor.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("a snapshot retired during an audio block survives until the next collection", "[graph][publisher]")
{
    AudioSnapshotPublisher publisher;

    auto original = std::make_shared<Snapshot>();

    const std::weak_ptr<Snapshot> lifetime = original;

    publisher.publish(std::move(original));

    std::latch reading(1);
    std::latch replaced(1);

    bool stable = false;

    std::thread audio([&]() {
        const Snapshot* const held = publisher.beginBlock();

        const auto generation = held->generation;

        reading.count_down();
        replaced.wait();

        stable = !lifetime.expired() && held->generation == generation && held != publisher.getPublished();

        publisher.endBlock();
    });

    reading.wait();

    publisher.publish(std::make_shared<Snapshot>());

    replaced.count_down();

    audio.join();

    CHECK(stable);

    publisher.publish(std::make_shared<Snapshot>());

    CHECK(lifetime.expired());
}

TEST_CASE("no snapshot is released while a block that reads it is still running, however publishing and blocks overlap", "[graph][publisher]")
{
    constexpr int publishedTotal = 5000;

    AudioSnapshotPublisher publisher;

    std::vector<Snapshot>          stored(publishedTotal);
    std::vector<std::atomic<bool>> released(publishedTotal);

    std::atomic<bool> publishing { true };

    std::latch firstBlock(1);

    int blocksRead       = 0;
    int releasedWhenRead = 0;

    const auto publishStored = [&](int index) {
        const auto markReleased = [&released, index](Snapshot*) { released[index].store(true); };

        publisher.publish(std::shared_ptr<Snapshot>(&stored[index], markReleased));
    };

    publishStored(0);

    std::thread audio([&]() {
        while (publishing.load()) {
            const Snapshot* const held = publisher.beginBlock();

            std::this_thread::yield();

            const auto heldIndex = std::distance(static_cast<const Snapshot*>(stored.data()), held);

            if (released[heldIndex].load()) {
                ++releasedWhenRead;
            }

            publisher.endBlock();

            if (blocksRead == 0) {
                firstBlock.count_down();
            }

            ++blocksRead;
        }
    });

    firstBlock.wait();

    for (int index = 1; index < publishedTotal; ++index) {
        publishStored(index);
    }

    publishing.store(false);

    audio.join();

    CHECK(blocksRead > 0);
    CHECK(releasedWhenRead == 0);

    publisher.publish(std::make_shared<Snapshot>());

    CHECK(std::ranges::all_of(released, [](const std::atomic<bool>& flag) { return flag.load(); }));
}

TEST_CASE("a chain built through the graph walks in order and loops", "[graph][traversal]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int storedRootId   = createRoot(graph, 0, 0);
    const int storedMiddleId = createChild(graph, storedRootId, 100, 0);
    const int storedLeafId   = createChild(graph, storedMiddleId, 200, 0);

    const NodeInfo::Id rootId   { storedRootId };
    const NodeInfo::Id middleId { storedMiddleId };
    const NodeInfo::Id leafId   { storedLeafId };

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(rootId, TraversalInfo::Settings {});
    logic.begin(nodes, rootId, 0);

    std::vector<std::optional<NodeInfo::Id>> visited { logic.primary.target };

    for (int step = 0; step < 6; ++step) {
        visited.push_back(logic.handleNodeEvent(nodes).enteredId);
    }

    const std::vector<std::optional<NodeInfo::Id>> expected { rootId, middleId, leafId, rootId, middleId, leafId, rootId };

    CHECK(visited == expected);
}

TEST_CASE("a modulator chain built through the graph walks like a node chain", "[graph][traversal][parity]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int storedRootId   = createRoot(graph, 0, 0);
    const int storedMiddleId = createChild(graph, storedRootId, 100, 0);
    const int storedLeafId   = createChild(graph, storedMiddleId, 200, 0);

    const juce::ValueTree modulatorRoot = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, storedRootId, NodeInfo::Position { 0, 200, 25 });

    const int storedModulatorRootId = modulatorRoot.getProperty(KitUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorMiddle = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, storedModulatorRootId, NodeInfo::Position { 100, 200, 25 });

    const int storedModulatorMiddleId = modulatorMiddle.getProperty(KitUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorLeaf = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, storedModulatorMiddleId, NodeInfo::Position { 200, 200, 25 });

    const int storedModulatorLeafId = modulatorLeaf.getProperty(KitUI::CanvasIdentifiers::Id);

    const NodeInfo::Id rootId            { storedRootId };
    const NodeInfo::Id middleId          { storedMiddleId };
    const NodeInfo::Id leafId            { storedLeafId };
    const NodeInfo::Id modulatorRootId   { storedModulatorRootId };
    const NodeInfo::Id modulatorMiddleId { storedModulatorMiddleId };
    const NodeInfo::Id modulatorLeafId   { storedModulatorLeafId };

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(rootId, TraversalInfo::Settings {});

    logic.mod.activate(modulatorRootId, rootId);

    logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, modulatorRootId);

    std::vector<std::optional<NodeInfo::Id>> visited { logic.mod.walker.target };

    for (int step = 0; step < 6; ++step) {
        static_cast<void>(logic.decideNextModulator(nodes));

        logic.mod.step();

        logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, logic.mod.walker.target);

        visited.push_back(logic.mod.walker.target);
    }

    const std::vector<std::optional<NodeInfo::Id>> expected { modulatorRootId, modulatorMiddleId, modulatorLeafId,
                                                              modulatorRootId, modulatorMiddleId, modulatorLeafId, modulatorRootId };

    CHECK(visited == expected);
    CHECK(nodes.find(middleId) != nullptr);
    CHECK(nodes.find(leafId)   != nullptr);
}

TEST_CASE("the published graph starts from its first unlinked root, or its first root when every root is linked", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int firstRootId   = createRoot(graph, 0, 0);
    const int secondRootId  = createRoot(graph, 0, 400);
    const int firstChildId  = createChild(graph, firstRootId, 100, 0);
    const int secondChildId = createChild(graph, secondRootId, 100, 400);

    const NodeInfo::Id firstRoot  { firstRootId };
    const NodeInfo::Id secondRoot { secondRootId };

    REQUIRE(firstRootId < secondRootId);

    CHECK(rebuildAndPublish(processor).startRootId == firstRoot);

    graph.connectNodes(firstChildId, secondRootId, nullptr);

    CHECK(rebuildAndPublish(processor).startRootId == firstRoot);

    graph.connectNodes(secondChildId, firstRootId, nullptr);

    CHECK(rebuildAndPublish(processor).startRootId == firstRoot);

    graph.disconnectNodes(firstChildId, secondRootId, nullptr);

    CHECK(rebuildAndPublish(processor).startRootId == secondRoot);
}

TEST_CASE("loading a patch leaves no node of the old one published when a root's id now belongs to another kind of node", "[graph]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor other;

    juce::MemoryBlock otherState;

    GraphState& graph      = processor.document.graphState;
    GraphState& otherGraph = other.document.graphState;

    createRoot(graph, 0, 0);

    const int oldRoot      = createRoot(graph, 0, 400);
    const int oldChild     = createChild(graph, oldRoot, 100, 400);
    const int otherRoot    = createRoot(otherGraph, 0, 0);
    const int reusedId     = createChild(otherGraph, otherRoot, 100, 0);
    const int nodesInOther = otherGraph.nodeMap.getNumChildren();

    REQUIRE(reusedId == oldRoot);

    rebuildAndPublish(processor);

    other.getStateInformation(otherState);

    const int otherStateSize = static_cast<int>(otherState.getSize());

    processor.setStateInformation(otherState.getData(), otherStateSize);

    const GraphSnapshot::NodeMap& nodes = *processor.snapshots.getPublished()->globalNodes;

    CHECK(nodes.find(NodeInfo::Id { oldChild }) == nullptr);
    CHECK(static_cast<int>(nodes.sortedById.size()) == nodesInOther);
    CHECK_FALSE(processor.rtGraphBuilder.isUpdatePending());
}

TEST_CASE("a child still reachable from a different tree keeps receiving pitch edits", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int first  = createRoot(graph, 0, 0);
    const int second = createRoot(graph, 0, 400);
    const int child  = createChild(graph, second, 100, 400);
    const int pitch  = 73;

    graph.connectNodes(first, child, nullptr);

    processor.rtGraphBuilder.handleAsyncUpdate();

    CHECK(processor.snapshots.getPublished()->globalNodes->sortedById.size() == 3);

    graph.disconnectNodes(second, child, nullptr);

    processor.rtGraphBuilder.handleAsyncUpdate();

    setNodePitch(graph, child, pitch);

    processor.rtGraphBuilder.handleAsyncUpdate();

    const auto* published = processor.snapshots.getPublished()->globalNodes->find(NodeInfo::Id { child });

    REQUIRE(published != nullptr);
    REQUIRE_FALSE(published->notes.empty());

    CHECK(published->notes.front().pitch == pitch);
}

TEST_CASE("a cross root arrow keeps each root's nodes in the published graph once, and the arrow still reaches the other root", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int firstRootId   = createRoot(graph, 0, 0);
    const int secondRootId  = createRoot(graph, 0, 400);
    const int firstChildId  = createChild(graph, firstRootId, 100, 0);
    const int secondChildId = createChild(graph, secondRootId, 100, 400);

    auto sameNodeId = [](const auto& left, const auto& right) { return left->nodeID == right->nodeID; };

    graph.connectNodes(firstChildId, secondRootId, nullptr);

    const GraphSnapshot::NodeMap& published = rebuildAndPublish(processor);

    const GraphSnapshot::Connection* const crossRootConnection = published.find(NodeInfo::Id { firstChildId })->findConnection(NodeInfo::Id { secondRootId });

    REQUIRE(crossRootConnection != nullptr);

    CHECK(std::ranges::adjacent_find(published.sortedById, sameNodeId) == published.sortedById.end());
    CHECK(published.find(NodeInfo::Id { secondChildId }) != nullptr);
    CHECK(crossRootConnection->isCrossRoot);
}

TEST_CASE("a restored graph indexes, numbers and walks like the one it was saved from", "[graph][traversal]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    std::vector<std::vector<std::optional<NodeInfo::Id>>> walks;

    const int storedRootId   = createRoot(original.document.graphState, 0, 0);
    const int storedEveryId  = createChild(original.document.graphState, storedRootId, 100, 0);
    const int storedSecondId = createChild(original.document.graphState, storedRootId, 100, 100);

    const NodeInfo::Id rootId   { storedRootId };
    const NodeInfo::Id everyId  { storedEveryId };
    const NodeInfo::Id secondId { storedSecondId };

    original.document.graphState.getNode(storedSecondId).setProperty(ValueTreeIdentifiers::CountLimit, 2, nullptr);

    restored.document.graphState.replaceState(original.document.graphState.nodeMap, original.document.graphState.traversals.map);

    CHECK(restored.document.graphState.allocateNodeId() == original.document.graphState.allocateNodeId());
    CHECK(restored.document.graphState.parentIdsOf      == original.document.graphState.parentIdsOf);
    CHECK(restored.document.graphState.getNode(storedEveryId).isValid());

    for (SequenceTreeAudioProcessor* processor : { &original, &restored }) {
        const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(*processor);

        NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

        TraversalLogic logic;

        logic.childSelector.nodeState.bind(rows, 0);

        logic.reset(rootId, TraversalInfo::Settings {});
        logic.begin(nodes, rootId, 0);

        std::vector<std::optional<NodeInfo::Id>> visited { logic.primary.target };

        for (int step = 0; step < 8; ++step) {
            visited.push_back(logic.handleNodeEvent(nodes).enteredId);
        }

        walks.push_back(visited);
    }

    const std::vector<std::optional<NodeInfo::Id>> expected { rootId, everyId, rootId, secondId, rootId, everyId, rootId, secondId, rootId };

    CHECK(walks[0] == expected);
    CHECK(walks[1] == expected);
}
