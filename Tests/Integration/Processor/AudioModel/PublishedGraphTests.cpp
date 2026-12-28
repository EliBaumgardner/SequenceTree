import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

enum class GraphEdit { AddRoot, AddChild, JoinNotes, CutArrow, RemoveNote, Undo, Redo };

struct LoadedValue
{
    juce::Identifier property;

    int GraphSnapshot::Node::* published = nullptr;

    int nodeId = 0;
    int value  = 0;
};

TEST_CASE("a snapshot retired during an audio block survives until the next collection", "[graph][publisher]")
{
    AudioSnapshotPublisher publisher;

    auto original = std::make_unique<Snapshot>();

    original->globalNodes = std::make_shared<GraphSnapshot::NodeMap>();

    const std::weak_ptr<GraphSnapshot::NodeMap> lifetime = original->globalNodes;

    publisher.publish(std::move(original));

    std::latch reading(1);
    std::latch replaced(1);

    bool stable = false;

    std::thread audio([&]() {
        const Snapshot* const held = publisher.handOff.beginBlock();

        const auto generation = held->generation;

        reading.count_down();
        replaced.wait();

        stable = !lifetime.expired() && held->generation == generation && held != publisher.handOff.published.get();

        publisher.handOff.endBlock();
    });

    reading.wait();

    publisher.publish(std::make_unique<Snapshot>());

    replaced.count_down();

    audio.join();

    CHECK(stable);

    publisher.publish(std::make_unique<Snapshot>());

    CHECK(lifetime.expired());
}

TEST_CASE("no snapshot is released while a block that reads it is still running, however publishing and blocks overlap", "[graph][publisher]")
{
    constexpr int publishedTotal = 5000;

    AudioSnapshotPublisher publisher;

    std::vector<GraphSnapshot::NodeMap> stored(publishedTotal);
    std::vector<std::atomic<bool>>      released(publishedTotal);

    std::atomic<bool> publishing { true };

    std::latch firstBlock(1);

    int blocksRead       = 0;
    int releasedWhenRead = 0;

    const auto publishStored = [&](int index) {
        const auto markReleased = [&released, index](GraphSnapshot::NodeMap*) { released[index].store(true); };

        auto snapshot = std::make_unique<Snapshot>();

        snapshot->globalNodes = std::shared_ptr<GraphSnapshot::NodeMap>(&stored[index], markReleased);

        publisher.publish(std::move(snapshot));
    };

    publishStored(0);

    std::thread audio([&]() {
        while (publishing.load()) {
            const Snapshot* const held = publisher.handOff.beginBlock();

            const GraphSnapshot::NodeMap* const firstStored = stored.data();
            const GraphSnapshot::NodeMap* const heldNodes   = held->globalNodes.get();

            const auto heldIndex = std::distance(firstStored, heldNodes);

            std::this_thread::yield();

            if (released[heldIndex].load()) {
                ++releasedWhenRead;
            }

            publisher.handOff.endBlock();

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

    publisher.publish(std::make_unique<Snapshot>());

    CHECK(std::ranges::all_of(released, [](const std::atomic<bool>& flag) { return flag.load(); }));
}

TEST_CASE("editing, publishing and saving the patch while blocks play keeps playback going and saves every note added", "[graph][publisher]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor reopened;

    GraphState& graph = processor.document.graphState;

    const double sampleRate = 48000.0;

    const int editCount  = 60;
    const int columnStep = 100;

    HostPlayHead playHead;

    juce::MemoryBlock savedState;

    std::atomic<int> noteOns { 0 };

    std::atomic<bool> playing { false };
    std::atomic<bool> editing { true };

    addPlayedChain(processor);

    const int nodesBefore = graph.nodeMap.getNumChildren();
    const int rootId      = JuceKit::CanvasTree::idOf(graph.nodeMap.getChild(0));

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);
    playHead.position.setPpqPosition(0.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, playedBlockSize);

    std::thread audio([&]() {
        juce::AudioBuffer<float> buffer(2, playedBlockSize);

        juce::MidiBuffer midi;

        midi.ensureSize(2048);

        while (editing.load()) {
            processor.processBlock(buffer, midi);

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }
            }

            playing.store(true);
            playing.notify_one();
        }
    });

    playing.wait(false);

    for (int edit = 0; edit < editCount; ++edit) {
        const int column = (edit + 1) * columnStep;

        createChild(graph, rootId, column, columnStep);
        rebuildAndPublish(processor);

        processor.getStateInformation(savedState);
    }

    editing.store(false);

    audio.join();

    const int savedSize = static_cast<int>(savedState.getSize());

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    reopened.setStateInformation(savedState.getData(), savedSize);

    CHECK(noteOns.load() > 0);
    CHECK(reopened.document.graphState.nodeMap.getNumChildren() == nodesBefore + editCount);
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

    const juce::ValueTree modulatorRoot = NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::ModulatorRoot, storedRootId, NodeInfo::Position { 0, 200, 25 });

    const int storedModulatorRootId = modulatorRoot.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorMiddle = NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::Modulator, storedModulatorRootId, NodeInfo::Position { 100, 200, 25 });

    const int storedModulatorMiddleId = modulatorMiddle.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorLeaf = NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::Modulator, storedModulatorMiddleId, NodeInfo::Position { 200, 200, 25 });

    const int storedModulatorLeafId = modulatorLeaf.getProperty(JuceKit::CanvasIdentifiers::Id);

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

    graph.connectNodes(firstChildId, secondRootId, JuceKit::Edit::untracked);

    CHECK(rebuildAndPublish(processor).startRootId == firstRoot);

    graph.connectNodes(secondChildId, firstRootId, JuceKit::Edit::untracked);

    CHECK(rebuildAndPublish(processor).startRootId == firstRoot);

    graph.disconnectNodes(firstChildId, secondRootId, JuceKit::Edit::untracked);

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

    const GraphSnapshot::NodeMap& nodes = *processor.snapshots.handOff.published->globalNodes;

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

    graph.connectNodes(first, child, JuceKit::Edit::untracked);

    processor.rtGraphBuilder.handleAsyncUpdate();

    CHECK(processor.snapshots.handOff.published->globalNodes->sortedById.size() == 3);

    graph.disconnectNodes(second, child, JuceKit::Edit::untracked);

    processor.rtGraphBuilder.handleAsyncUpdate();

    setNodePitch(graph, child, pitch);

    processor.rtGraphBuilder.handleAsyncUpdate();

    const auto* published = processor.snapshots.handOff.published->globalNodes->find(NodeInfo::Id { child });

    REQUIRE(published != nullptr);
    REQUIRE_FALSE(published->notes.empty());

    CHECK(published->notes.front().pitch == pitch);
}

TEST_CASE("changing only the instance letter of a traversal flag reaches the published graph", "[graph][traversal]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId = createRoot(graph, 0, 0);

    juce::ValueTree flag = NodeFactory(graph, JuceKit::Edit::untracked).createTraversalFlagNode(rootId, NodeInfo::Position { 100, 0, 25 });

    const int flagId = flag.getProperty(JuceKit::CanvasIdentifiers::Id);

    flag.setProperty(ValueTreeIdentifiers::TraversalFlagValue, 2, nullptr);

    CHECK(rebuildAndPublish(processor).find(NodeInfo::Id { flagId })->flag.traversal.key == TraversalInfo::Key { 2, 0 });

    flag.setProperty(ValueTreeIdentifiers::TraversalInstance, 1, nullptr);

    CHECK(rebuildAndPublish(processor).find(NodeInfo::Id { flagId })->flag.traversal.key == TraversalInfo::Key { 2, 1 });
}

TEST_CASE("a node saved without a count limit, or with one of zero, is published with a limit of one, so playback never divides by zero", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId    = createRoot(graph, 0, 0);
    const int missingId = createChild(graph, rootId, 100, 0);
    const int zeroId    = createChild(graph, rootId, 0, 100);

    graph.nodeIndex.find(missingId).removeProperty(ValueTreeIdentifiers::CountLimit, nullptr);
    graph.nodeIndex.find(zeroId).setProperty(ValueTreeIdentifiers::CountLimit, 0, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(NodeInfo::Id { missingId })->countLimit == 1);
    CHECK(nodes.find(NodeInfo::Id { zeroId })->countLimit    == 1);
}

TEST_CASE("a note and a dangling arrow saved with values outside their ranges are published with values inside them", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId = createRoot(graph, 0, 0);

    NodeFactory(graph, JuceKit::Edit::untracked).createDanglingArrow(graph.nodeIndex.find(rootId), { 200, 0 }, ArrowInfo::Settings {});

    juce::ValueTree note          = graph.getMidiNotes(rootId).getChild(0);
    juce::ValueTree danglingArrow = JuceKit::CanvasTree::danglingArrowsOf(graph.nodeIndex.find(rootId)).getChild(0);

    note.setProperty(ValueTreeIdentifiers::MidiPitch,    300, nullptr);
    note.setProperty(ValueTreeIdentifiers::MidiVelocity, -5,  nullptr);

    danglingArrow.setProperty(ValueTreeIdentifiers::CountLimit, 0, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node& root = *nodes.find(NodeInfo::Id { rootId });

    CHECK(root.notes[0].pitch    == 127);
    CHECK(root.notes[0].velocity == 0);

    CHECK(root.danglingArrows[0].countLimit == 1);
}

TEST_CASE("an edit to each value playback loads from a node reaches the published graph on its own", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const juce::ValueTree modulator = NodeFactory(graph, JuceKit::Edit::untracked).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 400, nodeRadius });

    const int modulatorId = modulator.getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::array<LoadedValue, 8> loadedValues { {
        { ValueTreeIdentifiers::CountLimit,        &GraphSnapshot::Node::countLimit,           childId,     7 },
        { ValueTreeIdentifiers::TriggerLimit,      &GraphSnapshot::Node::triggerLimit,         childId,     3 },
        { ValueTreeIdentifiers::SwitchCountLimit,  &GraphSnapshot::Node::switchCountLimit,     childId,     4 },
        { ValueTreeIdentifiers::SubLoopCountLimit, &GraphSnapshot::Node::subLoopCountLimit,    childId,     5 },
        { ValueTreeIdentifiers::RepeatValue,       &GraphSnapshot::Node::repeatValue,          childId,     6 },
        { ValueTreeIdentifiers::Probability,       &GraphSnapshot::Node::probability,          childId,     40 },
        { ValueTreeIdentifiers::LoopLimit,         &GraphSnapshot::Node::graphLoopLimit,       rootId,      8 },
        { ValueTreeIdentifiers::ModAmount,         &GraphSnapshot::Node::modulatorPitchOffset, modulatorId, 12 },
    } };

    rebuildAndPublish(processor);

    for (const LoadedValue& loaded : loadedValues) {
        graph.nodeIndex.find(loaded.nodeId).setProperty(loaded.property, loaded.value, nullptr);

        const GraphSnapshot::Node* const published = rebuildAndPublish(processor).find(NodeInfo::Id { loaded.nodeId });

        INFO(loaded.property.toString());

        REQUIRE(published != nullptr);

        CHECK(published->*loaded.published == loaded.value);
    }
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

    graph.connectNodes(firstChildId, secondRootId, JuceKit::Edit::untracked);

    const GraphSnapshot::NodeMap& published = rebuildAndPublish(processor);

    const GraphSnapshot::Connection* const crossRootConnection = published.find(NodeInfo::Id { firstChildId })->findConnection(NodeInfo::Id { secondRootId });

    REQUIRE(crossRootConnection != nullptr);

    CHECK(std::ranges::adjacent_find(published.sortedById, sameNodeId) == published.sortedById.end());
    CHECK(published.find(NodeInfo::Id { secondChildId }) != nullptr);
    CHECK(crossRootConnection->isCrossRoot);
}

static juce::String publishedStructure(SequenceTreeAudioProcessor& processor)
{
    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    juce::StringArray lines;

    for (const std::shared_ptr<const GraphSnapshot::Node>& node : nodes.sortedById) {
        const NodeInfo::Id parent = node->parentId.value_or(NodeInfo::Id { -1 });

        const int nodeId   = static_cast<int>(node->nodeID);
        const int treeId   = static_cast<int>(node->graphID);
        const int kind     = static_cast<int>(node->nodeType);
        const int parentId = static_cast<int>(parent);

        juce::String line = "node " + juce::String(nodeId) + " tree " + juce::String(treeId) + " kind " + juce::String(kind) + " parent " + juce::String(parentId) + " to";

        for (const GraphSnapshot::Connection& connection : node->connections) {
            line << " " << static_cast<int>(connection.childId) << " cross " << static_cast<int>(connection.isCrossRoot);
        }

        lines.add(line);
    }

    return lines.joinIntoString("\n");
}

static juce::String editGraphAtRandom(SequenceTreeAudioProcessor& processor, juce::Random& random, int column)
{
    static constexpr std::array<GraphEdit, 12> editMix { GraphEdit::AddRoot, GraphEdit::AddChild, GraphEdit::AddChild, GraphEdit::AddChild, GraphEdit::JoinNotes, GraphEdit::JoinNotes,
                                                         GraphEdit::JoinNotes, GraphEdit::CutArrow, GraphEdit::RemoveNote, GraphEdit::Undo, GraphEdit::Undo, GraphEdit::Redo };

    static constexpr int rootRow = 100;

    GraphState&        graph       = processor.document.graphState;
    juce::UndoManager& undoManager = processor.document.undoManager;

    const int editKinds = static_cast<int>(editMix.size());

    const GraphEdit kind = editMix[static_cast<std::size_t>(random.nextInt(editKinds))];

    const juce::ValueTree picked = graph.nodeMap.getChild(random.nextInt(graph.nodeMap.getNumChildren()));
    const juce::ValueTree other  = graph.nodeMap.getChild(random.nextInt(graph.nodeMap.getNumChildren()));
    const juce::ValueTree parent = graph.getNodeParent(JuceKit::CanvasTree::idOf(picked));

    const int pickedId = JuceKit::CanvasTree::idOf(picked);
    const int otherId  = JuceKit::CanvasTree::idOf(other);
    const int parentId = JuceKit::CanvasTree::idOf(parent);

    const bool isNote = picked.getType() == ValueTreeIdentifiers::NodeData;

    undoManager.beginNewTransaction();

    switch (kind) {
        case GraphEdit::AddRoot:
            NodeFactory(graph, JuceKit::Edit::join(undoManager)).createRootNode({ column, rootRow, nodeRadius });
            break;

        case GraphEdit::AddChild:
            NodeFactory(graph, JuceKit::Edit::join(undoManager)).createNode(pickedId, ValueTreeIdentifiers::NodeData, { column, 0, nodeRadius });
            break;

        case GraphEdit::JoinNotes:
            if (other.getType() == ValueTreeIdentifiers::NodeData) {
                graph.connectNodes(pickedId, otherId, JuceKit::Edit::join(undoManager));
            }
            break;

        case GraphEdit::CutArrow:
            if (isNote && parent.isValid()) {
                graph.disconnectNodes(parentId, pickedId, JuceKit::Edit::join(undoManager));
            }
            break;

        case GraphEdit::RemoveNote:
            if (isNote) {
                graph.removeNode(pickedId, JuceKit::Edit::join(undoManager));
            }
            break;

        case GraphEdit::Undo:
            undoManager.undo();
            break;

        case GraphEdit::Redo:
            undoManager.redo();
            break;
    }

    return "kind " + juce::String(static_cast<int>(kind)) + " on " + juce::String(pickedId);
}

TEST_CASE("after each of a run of edits the published graph is the one a rebuild and a reopened patch publish", "[graph][!shouldfail]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    juce::Random random(20261226);

    juce::StringArray rebuildDiffers;
    juce::StringArray reopenDiffers;

    const int editCount  = 200;
    const int columnStep = 100;

    const int firstRootId = createRoot(graph, 0, 0);

    createChild(graph, firstRootId, columnStep, 0);

    for (int edit = 0; edit < editCount; ++edit) {
        SequenceTreeAudioProcessor reopened;

        const int column = edit * columnStep;

        const juce::String editName = juce::String(edit) + " " + editGraphAtRandom(processor, random, column);
        const juce::String live     = publishedStructure(processor);

        processor.rtGraphBuilder.rebuildAllGraphs();
        reopened.document.graphState.replaceState(graph.nodeMap, graph.traversals.map);

        if (publishedStructure(processor) != live) {
            rebuildDiffers.add(editName);
        }

        if (publishedStructure(reopened) != live) {
            reopenDiffers.add(editName);
        }
    }

    CHECK(rebuildDiffers.joinIntoString(", ") == juce::String());
    CHECK(reopenDiffers.joinIntoString(", ") == juce::String());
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

    original.document.graphState.nodeIndex.find(storedSecondId).setProperty(ValueTreeIdentifiers::CountLimit, 2, nullptr);

    restored.document.graphState.replaceState(original.document.graphState.nodeMap, original.document.graphState.traversals.map);

    CHECK(restored.document.graphState.nodeIndex.allocateId() == original.document.graphState.nodeIndex.allocateId());
    CHECK(restored.document.graphState.nodeIndex.parentIdsOf      == original.document.graphState.nodeIndex.parentIdsOf);
    CHECK(restored.document.graphState.nodeIndex.find(storedEveryId).isValid());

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
