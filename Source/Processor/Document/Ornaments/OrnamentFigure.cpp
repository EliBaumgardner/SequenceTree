module SequenceTree.Processor;

void OrnamentFigure::setNodePosition(juce::ValueTree ornament, int nodeId, juce::Point<int> position, JuceKit::Edit edit)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree node   = JuceKit::CanvasTree::withId(figure, nodeId);

    FigureNoteProperties properties(node);

    const juce::Point<int> oldPosition = JuceKit::CanvasTree::positionOf(node);
    const juce::Point<int> delta       = position - oldPosition;

    const int oldRow = juce::roundToInt(oldPosition.y / OrnamentInfo::pixelsPerRow);
    const int newRow = juce::roundToInt(position.y / OrnamentInfo::pixelsPerRow);

    const int shiftedOffset = properties.offset + oldRow - newRow;
    const int clampedOffset = std::clamp(shiftedOffset, minimumOffset, maximumOffset);

    const auto followingIds = [&figure](int id) { return JuceKit::CanvasTree::targetsOf(JuceKit::CanvasTree::withId(figure, id)); };

    if (! node.isValid()) {
        return;
    }

    properties.offset.setValue(clampedOffset, edit);

    for (const juce::ValueTree& candidate : figure) {
        ArrowBindingOps::clearDurationOverride(JuceKit::CanvasTree::arrowTo(candidate, nodeId), edit);
    }

    for (const int movedId : JuceKit::CanvasTree::reach({ nodeId }, followingIds)) {
        const juce::ValueTree moved = JuceKit::CanvasTree::withId(figure, movedId);

        const juce::Point<int> movedTo = JuceKit::CanvasTree::positionOf(moved) + delta;

        if (moved.isValid()) {
            JuceKit::CanvasTree::setPosition(moved, movedTo, edit);
        }
    }
}

void OrnamentFigure::removeNode(juce::ValueTree ornament, int nodeId, JuceKit::Edit edit)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const juce::ValueTree node     = JuceKit::CanvasTree::withId(figure, nodeId);
    const juce::ValueTree outgoing = JuceKit::CanvasTree::arrowsOf(node).getChild(0);

    juce::ValueTree parent;
    juce::ValueTree incoming;

    FigureProperties figureProperties(figure);

    if (! node.isValid()) {
        return;
    }

    if (figureProperties.hostId == nodeId) {
        figureProperties.hostId.setValue(OrnamentInfo::noHostId, edit);
    }

    for (const juce::ValueTree& candidate : figure) {
        const juce::ValueTree connection = JuceKit::CanvasTree::arrowTo(candidate, nodeId);

        if (connection.isValid()) {
            parent   = candidate;
            incoming = connection;
        }
    }

    if (incoming.isValid() && outgoing.isValid()) {
        JuceKit::CanvasTree::setId(incoming, JuceKit::CanvasTree::idOf(outgoing), edit);
    }

    if (incoming.isValid() && ! outgoing.isValid()) {
        const juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(node);

        JuceKit::CanvasTree::arrowsOf(parent).removeChild(incoming, edit);

        if (danglingArrows.isValid() && danglingArrows.getNumChildren() > 0) {
            parent.appendChild(danglingArrows.createCopy(), edit);
        }
    }

    figure.removeChild(node, edit);
}

void OrnamentFigure::toggleHost(juce::ValueTree ornament, int nodeId, JuceKit::Edit edit)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    FigureProperties properties(figure);

    int hostId = nodeId;

    if (! JuceKit::CanvasTree::withId(figure, nodeId).isValid()) {
        return;
    }

    if (properties.hostId == nodeId) {
        hostId = OrnamentInfo::noHostId;
    }

    properties.hostId.setValue(hostId, edit);
}

void OrnamentFigure::addDanglingArrow(juce::ValueTree ornament, int nodeId, juce::Point<int> tipOffset, JuceKit::Edit edit)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const juce::ValueTree node           = JuceKit::CanvasTree::withId(figure, nodeId);
    const juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(node);

    juce::ValueTree danglingArrow {JuceKit::CanvasIdentifiers::DanglingArrow};

    ArrowInfo::Settings arrowInfo;

    if (! node.isValid()) {
        return;
    }

    if (danglingArrows.getNumChildren() > 0) {
        JuceKit::CanvasTree::setTip(danglingArrows.getChild(0), tipOffset, edit);

        return;
    }

    arrowInfo.xBinding = ArrowInfo::Binding::DurationBind;
    arrowInfo.yBinding = ArrowInfo::Binding::NoBind;

    JuceKit::CanvasTree::setTip(danglingArrow, tipOffset, JuceKit::Edit::untracked);

    ArrowBindingOps::setArrowInfo(danglingArrow, arrowInfo, JuceKit::Edit::untracked);

    JuceKit::CanvasTree::addDanglingArrow(node, danglingArrow, edit);
}

void OrnamentFigure::removeDanglingArrow(juce::ValueTree ornament, JuceKit::Edit edit)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    for (juce::ValueTree node : figure) {
        const juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(node);

        if (danglingArrows.isValid()) {
            node.removeChild(danglingArrows, edit);
        }
    }
}

void OrnamentFigure::setLastNodeLength(juce::ValueTree ornament, juce::Point<int> tipOffset, JuceKit::Edit edit)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    for (const juce::ValueTree& node : figure) {
        juce::ValueTree danglingArrow = JuceKit::CanvasTree::danglingArrowsOf(node).getChild(0);

        if (danglingArrow.isValid()) {
            JuceKit::CanvasTree::setTip(danglingArrow, tipOffset, edit);

            return;
        }
    }

    for (const juce::ValueTree& node : figure) {
        if (JuceKit::CanvasTree::arrowsOf(node).getNumChildren() == 0) {
            addDanglingArrow(ornament, JuceKit::CanvasTree::idOf(node), tipOffset, edit);

            return;
        }
    }
}

juce::ValueTree OrnamentFigure::addNode(juce::ValueTree ornament, std::optional<int> parentNodeId, juce::Point<int> position, JuceKit::Edit edit)
{
    OrnamentProperties properties(ornament);

    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    juce::ValueTree parent;
    juce::ValueTree node   {ValueTreeIdentifiers::OrnamentNoteData};

    const int nodeId           = properties.nextFigureNodeId;
    const int nextFigureNodeId = nodeId + 1;

    ArrowInfo::Settings arrowInfo;

    FigureNoteProperties noteProperties(node);

    if (! figure.isValid() || (! parentNodeId.has_value() && figure.getNumChildren() > 0)) {
        return {};
    }

    if (parentNodeId.has_value()) {
        parent = JuceKit::CanvasTree::withId(figure, *parentNodeId);

        if (! parent.isValid() || JuceKit::CanvasTree::arrowsOf(parent).getNumChildren() > 0) {
            return {};
        }
    }

    arrowInfo.xBinding = ArrowInfo::Binding::DurationBind;
    arrowInfo.yBinding = ArrowInfo::Binding::NoBind;

    JuceKit::CanvasTree::setId(node, nodeId, JuceKit::Edit::untracked);
    JuceKit::CanvasTree::setPosition(node, position, JuceKit::Edit::untracked);

    noteProperties.offset      .setValue(0,                      JuceKit::Edit::untracked);
    noteProperties.velocity    .setValue(defaultVelocityPercent, JuceKit::Edit::untracked);
    properties.nextFigureNodeId.setValue(nextFigureNodeId,       edit);

    node.appendChild(juce::ValueTree(JuceKit::CanvasIdentifiers::NodeChildrenIds), JuceKit::Edit::untracked);

    if (parent.isValid()) {
        juce::ValueTree connection {ValueTreeIdentifiers::NodeId};

        JuceKit::CanvasTree::setId(connection, nodeId, JuceKit::Edit::untracked);

        ArrowBindingOps::setArrowInfo(connection, arrowInfo, JuceKit::Edit::untracked);

        JuceKit::CanvasTree::arrowsOf(parent).appendChild(connection, edit);
        parent.removeChild(JuceKit::CanvasTree::danglingArrowsOf(parent), edit);
    }

    figure.appendChild(node, edit);

    return node;
}

bool OrnamentFigure::isComplete(const juce::ValueTree& ornament)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const FigureProperties properties(figure);

    const int storedHostId = properties.hostId;

    double totalWeight = 0.0;

    for (const OrnamentInfo::Step& step : steps(figure)) {
        totalWeight += step.durationWeight;
    }

    return JuceKit::CanvasTree::withId(figure, storedHostId).isValid()
           && figure.getNumChildren() > 1 && totalWeight > 0;
}

std::vector<OrnamentInfo::Step> OrnamentFigure::steps(const juce::ValueTree& figure)
{
    juce::ValueTree node;

    const FigureProperties properties(figure);

    const int hostId = properties.hostId;

    std::vector<OrnamentInfo::Step> steps;

    std::set<int> pointedAt;

    for (const juce::ValueTree& candidate : figure) {
        for (const int targetId : JuceKit::CanvasTree::targetsOf(candidate)) {
            pointedAt.insert(targetId);
        }
    }

    for (const juce::ValueTree& candidate : figure) {
        const int candidateId = JuceKit::CanvasTree::idOf(candidate);

        if (pointedAt.count(candidateId) == 0) {
            node = candidate;

            break;
        }
    }

    walkChain(node, figure, hostId, steps);

    return steps;
}

OrnamentStatus OrnamentFigure::statusOf(const juce::ValueTree& ornament)
{
    const juce::ValueTree published = ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament);

    juce::ValueTree current    = ornament.createCopy();
    juce::ValueTree comparable {ValueTreeIdentifiers::OrnamentData};

    if (! published.isValid()) {
        return OrnamentStatus::Draft;
    }

    current.removeChild(current.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), JuceKit::Edit::untracked);

    comparable.copyPropertiesAndChildrenFrom(published, JuceKit::Edit::untracked);

    if (comparable.isEquivalentTo(current)) {
        return OrnamentStatus::Published;
    }

    return OrnamentStatus::ChangesPending;
}

void OrnamentFigure::walkChain(juce::ValueTree node, const juce::ValueTree& figure, int hostId, std::vector<OrnamentInfo::Step>& steps)
{
    double previousDurationWeight = 0.0;

    for (int visited = 0; node.isValid() && visited < figure.getNumChildren(); ++visited) {
        const juce::ValueTree connection    = JuceKit::CanvasTree::arrowsOf(node).getChild(0);
        const juce::ValueTree danglingArrow = JuceKit::CanvasTree::danglingArrowsOf(node).getChild(0);

        juce::ValueTree next;

        const FigureNoteProperties note(node);

        OrnamentInfo::Step step { OrnamentInfo::NodeKind::Note, 0, defaultVelocityPercent, 0 };

        DocumentSchema::loadNumber(note.offset,   minimumOffset,          maximumOffset,          step.offset);
        DocumentSchema::loadNumber(note.velocity, minimumVelocityPercent, maximumVelocityPercent, step.velocityPercent);

        if (connection.isValid()) {
            next = JuceKit::CanvasTree::withId(figure, JuceKit::CanvasTree::idOf(connection));
        }

        if (JuceKit::CanvasTree::idOf(node) == hostId) {
            step.kind = OrnamentInfo::NodeKind::Host;
        }

        if (next.isValid()) {
            const juce::Point<int> length = JuceKit::CanvasTree::positionOf(next) - JuceKit::CanvasTree::positionOf(node);

            const ArrowInfo::Settings connectionInfo = ArrowBindingOps::getArrowInfo(connection);

            step.durationWeight    = ArrowInfo::Settings::durationFromDelta(connectionInfo, length.x, length.y);
            previousDurationWeight = step.durationWeight;
        }
        else if (danglingArrow.isValid()) {
            const juce::Point<int> tip = JuceKit::CanvasTree::tipOf(danglingArrow);

            step.durationWeight = ArrowInfo::Settings::durationFromDelta(ArrowBindingOps::getArrowInfo(danglingArrow), tip.x, tip.y);
        }
        else {
            step.durationWeight = previousDurationWeight;
        }

        if (step.durationWeight > 0) {
            steps.push_back(step);
        }

        node = next;
    }
}
