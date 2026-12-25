module SequenceTree.Editor;

import :Modulator;
import :TraversalFlagNode;

NodeCanvas::NodeCanvas(GraphDocument& graphDocument, AudioUIBridge& bridge, OrnamentLibraries& ornamentLibraries, KitUI::CustomLookAndFeel& lookAndFeel)
    : NodeArrowCanvas  (graphDocument),
      graphState       (graphDocument.graphState),
      drainer          (*this, bridge, graphState),
      encapsulationView(*this, graphState, tools.mouseTargets),
      ornamentMarks    (*this, ornamentLibraries),
      gridMultiplier   (*this, graphDocument.canvasSettings, ValueTreeIdentifiers::GraphGridMultiplier, ArrowInfo::pixelsPerGridSpace)
{
    addChildComponent(durationArrowView);

    setWantsKeyboardFocus(true);

    setLookAndFeel(&lookAndFeel);
}

NodeCanvas::~NodeCanvas()
{
    clearCanvas();
}

void NodeCanvas::paint(juce::Graphics& graphics)
{
    KitUI::EditCanvas::paint(graphics);

    if (tools.active == CanvasTool::Paint && valueField.renderer.image.isValid()) {
        graphics.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        graphics.drawImageTransformed(valueField.renderer.image, valueField.renderer.imageToGraph.followedBy(viewTransform));
    }
}

void NodeCanvas::rebuildFromNodeMap(const juce::ValueTree& stateTree)
{
    std::unordered_map<int, juce::ValueTree> rootNodeMap;

    KitUI::EditCanvas::rebuildFromNodeMap(stateTree);

    for (const juce::ValueTree& nodeTree : stateTree) {
        if (nodeTree.getType() == ValueTreeIdentifiers::RootNodeData) {
            rootNodeMap[JuceKit::CanvasTree::idOf(nodeTree)] = nodeTree;
        }
    }

    encapsulationView.collapseAll();

    if (!gridOriginSet && !rootNodeMap.empty()) {
        const NodeInfo::Position rootPosition = graphState.getNodePosition(rootNodeMap.begin()->first);

        gridOrigin    = { static_cast<float>(rootPosition.xPosition), static_cast<float>(rootPosition.yPosition) };
        gridOriginSet = true;
    }
}

void NodeCanvas::handleAsyncUpdate()
{
    std::vector<int> changedValueIds;

    bool fieldLayoutChanged = false;

    drainer.drainAll();

    for (const AsyncUpdate& update : asyncUpdates) {
        if (update.type == AsyncUpdateType::ValueChanged && std::ranges::find(changedValueIds, update.nodeId) == changedValueIds.end()) {
            changedValueIds.push_back(update.nodeId);
        }
        else if (update.type == AsyncUpdateType::NodeAdded || update.type == AsyncUpdateType::NodeRemoved || update.type == AsyncUpdateType::NodeMoved) {
            fieldLayoutChanged = true;
        }
    }

    KitUI::EditCanvas::handleAsyncUpdate();

    if (tools.active != CanvasTool::Paint) {
        return;
    }

    if (fieldLayoutChanged) {
        valueField.refresh();

        return;
    }

    for (const int nodeId : changedValueIds) {
        valueField.refreshAround(nodeId);
    }
}

void NodeCanvas::nodeCreated(KitUI::CanvasNode& canvasNode)
{
    Node& node = static_cast<Node&>(canvasNode);

    const juce::ValueTree midiNotes = node.nodeValueTree.getChildWithName(ValueTreeIdentifiers::MidiNotesData);

    const NodeProperties properties(node.nodeValueTree);

    juce::String colourText = properties.nodeColour;

    if (properties.nodeColour.isUsingDefault()) {
        colourText = KitUI::CustomLookAndFeel::get(*this).defaultNodeColour.toString();
    }

    node.midiNoteData = midiNotes.getChildWithName(ValueTreeIdentifiers::MidiNoteData);
    node.nodeColour   = juce::Colour::fromString(colourText);

    if (node.nodeType == NodeInfo::Kind::TraversalFlag) {
        node.onHoverChanged = [&node](bool hovered) {
            for (auto& [childId, arrow] : node.nodeArrows) {
                if (arrow != nullptr) {
                    Arrow& flagArrow = static_cast<Arrow&>(*arrow);

                    flagArrow.sourceHovered = hovered;

                    const bool showArrow = hovered || flagArrow.proximityHovered;

                    flagArrow.setHoverFade(showArrow);
                }
            }
        };
    }

    node.bindToTree();
    node.setDisplayMode(displayMode);
    node.setInterceptsMouseClicks(tools.mouseTargets.nodes, tools.mouseTargets.nodeParts);

    ornamentMarks.refresh(node);
}

void NodeCanvas::nodeAdded(KitUI::CanvasNode& node)
{
    const juce::ValueTree nodeTree = node.nodeValueTree;

    const NodeProperties properties(nodeTree);

    const int owningEncapsulatorId = properties.encapsulatorId;

    if (nodeTree.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        encapsulationView.collapse(node.nodeId);
    }

    if (auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeManager.find(owningEncapsulatorId))) {
        if (owningEncapsulator->isExpanded) {
            encapsulationView.refreshMembership(owningEncapsulatorId);
        }
        else {
            encapsulationView.collapse(owningEncapsulatorId);
        }
    }

    if (!gridOriginSet && nodeTree.getType() == ValueTreeIdentifiers::RootNodeData) {
        const NodeInfo::Position rootPosition = graphState.getNodePosition(node.nodeId);

        gridOrigin    = { static_cast<float>(rootPosition.xPosition), static_cast<float>(rootPosition.yPosition) };
        gridOriginSet = true;
    }
}

void NodeCanvas::nodeRemoving(KitUI::CanvasNode& node)
{
    const NodeProperties properties(node.nodeValueTree);

    const int encapsulatorId = properties.encapsulatorId;

    if (auto* const encapsulator = dynamic_cast<Encapsulator*>(&node)) {
        encapsulationView.showMembers(encapsulator->memberNodeIds);
    }

    encapsulationView.refreshMembership(encapsulatorId);

    if (nodeManager.all().size() == 1) {
        gridOriginSet = false;
        gridVisible   = false;
    }
}

void NodeCanvas::prepareArrow(KitUI::CanvasArrow& arrow)
{
    const Node* const startNode = static_cast<const Node*>(arrow.startNode);

    const bool isShown = ! startNode->isCollapsed || startNode->isCollapsedExit;

    static_cast<Arrow&>(arrow).valueEditor->bindEditor(arrow.arrowTree, ValueTreeIdentifiers::CountLimit);
    static_cast<Arrow&>(arrow).hideLiveTrails(playbackOverlay.liveTrailsHidden);

    arrow.setVisible(isShown);
}

void NodeCanvas::connectionCreated(KitUI::CanvasArrow& arrow)
{
    const Node* const startNode = static_cast<const Node*>(arrow.startNode);

    if (startNode->nodeType == NodeInfo::Kind::TraversalFlag) {
        static_cast<Arrow&>(arrow).sourceHovered = startNode->isHovered;

        arrow.initHoverState(startNode->isHovered);
    }
}

void NodeCanvas::updateApplied(const AsyncUpdate& update)
{
    Node* const node = static_cast<Node*>(nodeManager.find(update.nodeId));

    if (node == nullptr) {
        return;
    }

    if (update.property == ValueTreeIdentifiers::NodeColour) {
        const NodeProperties properties(node->nodeValueTree);

        juce::String colourText = properties.nodeColour;

        if (properties.nodeColour.isUsingDefault()) {
            colourText = KitUI::CustomLookAndFeel::get(*this).defaultNodeColour.toString();
        }

        node->nodeColour = juce::Colour::fromString(colourText);

        node->repaint();

        if (const auto* const encapsulator = dynamic_cast<const Encapsulator*>(node)) {
            encapsulationView.recolourGroup(*encapsulator);
        }
    }

    if (update.property == ValueTreeIdentifiers::OrnamentUid) {
        ornamentMarks.refresh(*node);
    }

    if (update.property == ValueTreeIdentifiers::ArrowDuration || update.property == ValueTreeIdentifiers::ArrowDurationRatio) {
        arrowManager.refreshFor(node);
    }
}

void NodeCanvas::applyViewTransform(const juce::AffineTransform& newViewTransform, float zoom)
{
    const bool zoomChanged = !juce::exactlyEqual(zoom, valueField.viewZoom);

    viewTransform       = newViewTransform;
    modelTransform      = newViewTransform.inverted();
    valueField.viewZoom = zoom;

    if (zoomChanged) {
        valueField.updateBrushCursor();
    }

    // The brush tracks pitch or velocity at screen positions. After a pan or zoom, rebuild that
    // map before the stroke can apply one node's value to another.
    valueField.reseedStroke();
}

void NodeCanvas::setDisplayMode(Node::DisplayMode mode)
{
    displayMode = mode;

    for (auto& [nodeId, node] : nodeManager.all()) {
        static_cast<Node*>(node.get())->setDisplayMode(mode);
    }
}

void NodeCanvas::fadeFlagArrows(juce::Point<float> cursor)
{
    for (KitUI::CanvasArrow* const arrow : arrowManager.all()) {
        if (arrow->startNode == nullptr || arrow->endNode == nullptr) {
            continue;
        }

        if (static_cast<const Node*>(arrow->startNode)->nodeType != NodeInfo::Kind::TraversalFlag) {
            continue;
        }

        Arrow* const flagArrow = static_cast<Arrow*>(arrow);

        const float distance = KitUI::CanvasHitTester::distanceToSegment(cursor, arrow->startNode->getNodeCentre().toFloat(), arrow->endNode->getNodeCentre().toFloat());

        const bool nearby = distance < flagProximityRadius;

        if (nearby != flagArrow->proximityHovered) {
            flagArrow->proximityHovered = nearby;

            flagArrow->setHoverFade(flagArrow->sourceHovered || flagArrow->proximityHovered);
        }
    }
}

juce::Point<int> NodeCanvas::drawnPosition(const juce::ValueTree& nodeTree) const
{
    const NodeProperties properties(nodeTree);

    const int nodeId         = JuceKit::CanvasTree::idOf(nodeTree);
    const int encapsulatorId = properties.encapsulatorId;

    const juce::ValueTree encapsulator = graphState.nodeIndex.find(encapsulatorId);

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeManager.find(encapsulatorId));

    const bool isDrawnAtOwner = encapsulator.isValid() && (owningEncapsulator == nullptr || ! owningEncapsulator->isExpanded);

    juce::Point<int> position = KitUI::EditCanvas::drawnPosition(nodeTree);

    if (isDrawnAtOwner) {
        position = KitUI::EditCanvas::drawnPosition(encapsulator);
    }

    return position + encapsulationView.collapsedSpanShift(nodeId);
}

std::unique_ptr<KitUI::CanvasNode> NodeCanvas::makeNode(const juce::ValueTree& nodeTree)
{
    const juce::Identifier treeType = nodeTree.getType();

    juce::UndoManager& undoManager = document.undoManager;

    std::unique_ptr<Node> node;

    if (treeType == ValueTreeIdentifiers::RootNodeData) {
        node = std::make_unique<RootNode>(undoManager, graphState);
    }
    else if (treeType == ValueTreeIdentifiers::NodeData) {
        node = std::make_unique<Node>(undoManager);
        node->takesArrows = true;
    }
    else if (treeType == ValueTreeIdentifiers::AlternativeNodeData) {
        node = std::make_unique<Node>(undoManager);
        node->arrowPointsToParent = true;
    }
    else if (treeType == ValueTreeIdentifiers::TraversalFlagData) {
        node = std::make_unique<TraversalFlagNode>(undoManager, graphState);
    }
    else if (treeType == ValueTreeIdentifiers::ModulatorData
          || treeType == ValueTreeIdentifiers::ModulatorRootData) {
        node = std::make_unique<Modulator>(undoManager);
    }
    else if (treeType == ValueTreeIdentifiers::AlternativeModulatorData) {
        node = std::make_unique<Modulator>(undoManager);
        node->arrowPointsToParent = true;
    }
    else if (treeType == ValueTreeIdentifiers::EncapsulatorData) {
        node = std::make_unique<Encapsulator>(undoManager, graphState, nodeManager, encapsulationView);
    }

    if (node != nullptr) {
        node->nodeType = GraphState::kindOf(nodeTree);
    }

    return node;
}
