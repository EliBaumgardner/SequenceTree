module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

void OrnamentFigure::setNodePosition(juce::ValueTree ornament, int nodeId, juce::Point<int> position, juce::UndoManager* undoManager)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree node  = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId);
    juce::ValueTree moved = node;

    FigureNoteProperties properties(node);

    const int oldX          = node.getProperty(KitUI::CanvasIdentifiers::XPosition);
    const int oldY          = node.getProperty(KitUI::CanvasIdentifiers::YPosition);

    const int oldRow        = juce::roundToInt(oldY / OrnamentInfo::pixelsPerRow);
    const int newRow        = juce::roundToInt(position.y / OrnamentInfo::pixelsPerRow);
    const int rowShift      = oldRow - newRow;

    const int oldOffset     = properties.offset;
    const int shiftedOffset = oldOffset + rowShift;
    const int clampedOffset = std::clamp(shiftedOffset, -maximumOffset, maximumOffset);

    const juce::Point<int> oldPosition { oldX, oldY };
    const juce::Point<int> delta = position - oldPosition;

    auto clearDurationOverride = [undoManager](juce::ValueTree arrowTree) {
        ArrowProperties arrow(arrowTree);

        if (arrow.durationOverride != ArrowInfo::noDurationOverride) {
            arrow.durationOverride.setValue(ArrowInfo::noDurationOverride, undoManager);
        }
    };

    if (! node.isValid()) {
        return;
    }

    properties.offset.setValue(clampedOffset, undoManager);

    for (const juce::ValueTree& candidate : figure) {
        clearDurationOverride(candidate.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId));
    }

    for (int visited = 0; moved.isValid() && visited < figure.getNumChildren(); ++visited) {
        const juce::ValueTree outgoing = moved.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0);

        const juce::Point<int> movedFrom { moved.getProperty(KitUI::CanvasIdentifiers::XPosition), moved.getProperty(KitUI::CanvasIdentifiers::YPosition) };
        const juce::Point<int> movedTo = movedFrom + delta;

        moved.setProperty(KitUI::CanvasIdentifiers::XPosition, movedTo.x, undoManager);
        moved.setProperty(KitUI::CanvasIdentifiers::YPosition, movedTo.y, undoManager);

        clearDurationOverride(outgoing);

        moved = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, outgoing.getProperty(KitUI::CanvasIdentifiers::Id, -1));
    }
}

void OrnamentFigure::removeNode(juce::ValueTree ornament, int nodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const juce::ValueTree node     = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId);
    const juce::ValueTree outgoing = node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0);

    juce::ValueTree parent;
    juce::ValueTree incoming;

    juce::CachedValue<int> hostId(figure, ValueTreeIdentifiers::OrnamentHostId, nullptr, noHostId);

    if (! node.isValid()) {
        return;
    }

    if (hostId == nodeId) {
        hostId.setValue(noHostId, undoManager);
    }

    for (const juce::ValueTree& candidate : figure) {
        const juce::ValueTree connection = candidate.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId);

        if (connection.isValid()) {
            parent   = candidate;
            incoming = connection;
        }
    }

    if (incoming.isValid() && outgoing.isValid()) {
        incoming.setProperty(KitUI::CanvasIdentifiers::Id, outgoing.getProperty(KitUI::CanvasIdentifiers::Id), undoManager);
    }

    if (incoming.isValid() && ! outgoing.isValid()) {
        const juce::ValueTree danglingArrows = node.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows);

        parent.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).removeChild(incoming, undoManager);

        if (danglingArrows.isValid() && danglingArrows.getNumChildren() > 0) {
            parent.appendChild(danglingArrows.createCopy(), undoManager);
        }
    }

    figure.removeChild(node, undoManager);
}

void OrnamentFigure::toggleHost(juce::ValueTree ornament, int nodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::CachedValue<int> storedHostId(figure, ValueTreeIdentifiers::OrnamentHostId, nullptr, noHostId);

    int hostId = nodeId;

    if (! figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId).isValid()) {
        return;
    }

    if (storedHostId == nodeId) {
        hostId = noHostId;
    }

    storedHostId.setValue(hostId, undoManager);
}

void OrnamentFigure::addDanglingArrow(juce::ValueTree ornament, int nodeId, juce::Point<int> tipOffset, juce::UndoManager* undoManager)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree node           = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, nodeId);
    juce::ValueTree danglingArrows = node.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows);
    juce::ValueTree danglingArrow  {KitUI::CanvasIdentifiers::DanglingArrow};

    ArrowInfo::Settings arrowInfo;

    if (! node.isValid()) {
        return;
    }

    if (! danglingArrows.isValid()) {
        danglingArrows = juce::ValueTree(KitUI::CanvasIdentifiers::DanglingArrows);

        node.appendChild(danglingArrows, undoManager);
    }

    if (danglingArrows.getNumChildren() > 0) {
        danglingArrows.getChild(0).setProperty(KitUI::CanvasIdentifiers::ArrowTipX, tipOffset.x, undoManager);
        danglingArrows.getChild(0).setProperty(KitUI::CanvasIdentifiers::ArrowTipY, tipOffset.y, undoManager);

        return;
    }

    arrowInfo.xBinding = ArrowInfo::Binding::DurationBind;
    arrowInfo.yBinding = ArrowInfo::Binding::NoBind;

    danglingArrow.setProperty(KitUI::CanvasIdentifiers::ArrowTipX, tipOffset.x, nullptr);
    danglingArrow.setProperty(KitUI::CanvasIdentifiers::ArrowTipY, tipOffset.y, nullptr);

    ArrowBindingOps::setArrowInfo(danglingArrow, arrowInfo, nullptr);

    danglingArrows.appendChild(danglingArrow, undoManager);
}

void OrnamentFigure::removeDanglingArrow(juce::ValueTree ornament, juce::UndoManager* undoManager)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    for (juce::ValueTree node : figure) {
        const juce::ValueTree danglingArrows = node.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows);

        if (danglingArrows.isValid()) {
            node.removeChild(danglingArrows, undoManager);
        }
    }
}

void OrnamentFigure::setLastNodeLength(juce::ValueTree ornament, juce::Point<int> tipOffset, juce::UndoManager* undoManager)
{
    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    for (const juce::ValueTree& node : figure) {
        juce::ValueTree danglingArrow = node.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows).getChild(0);

        if (danglingArrow.isValid()) {
            danglingArrow.setProperty(KitUI::CanvasIdentifiers::ArrowTipX, tipOffset.x, undoManager);
            danglingArrow.setProperty(KitUI::CanvasIdentifiers::ArrowTipY, tipOffset.y, undoManager);

            return;
        }
    }

    for (const juce::ValueTree& node : figure) {
        if (node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getNumChildren() == 0) {
            addDanglingArrow(ornament, node.getProperty(KitUI::CanvasIdentifiers::Id), tipOffset, undoManager);

            return;
        }
    }
}

juce::ValueTree OrnamentFigure::addNode(juce::ValueTree ornament, std::optional<int> parentNodeId, juce::Point<int> position, juce::UndoManager* undoManager)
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
        parent = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, *parentNodeId);

        if (! parent.isValid() || parent.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getNumChildren() > 0) {
            return {};
        }
    }

    arrowInfo.xBinding = ArrowInfo::Binding::DurationBind;
    arrowInfo.yBinding = ArrowInfo::Binding::NoBind;

    node.setProperty(KitUI::CanvasIdentifiers::Id,                   nodeId,                 nullptr);
    node.setProperty(KitUI::CanvasIdentifiers::XPosition,            position.x,             nullptr);
    node.setProperty(KitUI::CanvasIdentifiers::YPosition,            position.y,             nullptr);

    noteProperties.offset      .setValue(0,                      nullptr);
    noteProperties.velocity    .setValue(defaultVelocityPercent, nullptr);
    properties.nextFigureNodeId.setValue(nextFigureNodeId,       undoManager);

    node.appendChild(juce::ValueTree(KitUI::CanvasIdentifiers::NodeChildrenIds), nullptr);

    if (parent.isValid()) {
        juce::ValueTree connection {ValueTreeIdentifiers::NodeId};

        connection.setProperty(KitUI::CanvasIdentifiers::Id, nodeId, nullptr);

        ArrowBindingOps::setArrowInfo(connection, arrowInfo, nullptr);

        parent.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).appendChild(connection, undoManager);
        parent.removeChild(parent.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows), undoManager);
    }

    figure.appendChild(node, undoManager);

    return node;
}

bool OrnamentFigure::isComplete(const juce::ValueTree& ornament)
{
    juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const juce::CachedValue<int> hostId(figure, ValueTreeIdentifiers::OrnamentHostId, nullptr, noHostId);

    const int storedHostId = hostId;

    double totalWeight = 0.0;

    for (const OrnamentInfo::Step& step : steps(figure)) {
        totalWeight += step.durationWeight;
    }

    return figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, storedHostId).isValid()
           && figure.getNumChildren() > 1 && totalWeight > 0;
}

std::vector<OrnamentInfo::Step> OrnamentFigure::steps(const juce::ValueTree& figure)
{
    juce::ValueTree figureTree = figure;
    juce::ValueTree node;

    const juce::CachedValue<int> storedHostId(figureTree, ValueTreeIdentifiers::OrnamentHostId, nullptr, noHostId);

    const int hostId = storedHostId;

    std::vector<OrnamentInfo::Step> steps;

    std::set<int> pointedAt;

    for (const juce::ValueTree& candidate : figure) {
        for (const juce::ValueTree& connection : candidate.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds)) {
            const int targetId = connection.getProperty(KitUI::CanvasIdentifiers::Id);

            pointedAt.insert(targetId);
        }
    }

    for (const juce::ValueTree& candidate : figure) {
        const int candidateId = candidate.getProperty(KitUI::CanvasIdentifiers::Id);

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

    current.removeChild(current.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), nullptr);

    comparable.copyPropertiesAndChildrenFrom(published, nullptr);

    if (comparable.isEquivalentTo(current)) {
        return OrnamentStatus::Published;
    }

    return OrnamentStatus::ChangesPending;
}

void OrnamentFigure::walkChain(juce::ValueTree node, const juce::ValueTree& figure, int hostId, std::vector<OrnamentInfo::Step>& steps)
{
    double previousDurationWeight = 0.0;

    for (int visited = 0; node.isValid() && visited < figure.getNumChildren(); ++visited) {
        const juce::ValueTree connection    = node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0);
        const juce::ValueTree danglingArrow = node.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows).getChild(0);

        const int nodeX = node.getProperty(KitUI::CanvasIdentifiers::XPosition);
        const int nodeY = node.getProperty(KitUI::CanvasIdentifiers::YPosition);

        juce::ValueTree next;

        const FigureNoteProperties note(node);

        OrnamentInfo::Step step { OrnamentInfo::NodeKind::Note, note.offset, note.velocity, 0 };

        if (connection.isValid()) {
            next = figure.getChildWithProperty(KitUI::CanvasIdentifiers::Id, connection.getProperty(KitUI::CanvasIdentifiers::Id));
        }

        if (static_cast<int>(node.getProperty(KitUI::CanvasIdentifiers::Id)) == hostId) {
            step.kind = OrnamentInfo::NodeKind::Host;
        }

        if (next.isValid()) {
            const int nextX  = next.getProperty(KitUI::CanvasIdentifiers::XPosition);
            const int nextY  = next.getProperty(KitUI::CanvasIdentifiers::YPosition);
            const int deltaX = nextX - nodeX;
            const int deltaY = nextY - nodeY;

            const ArrowInfo::Settings connectionInfo = ArrowBindingOps::getArrowInfo(connection);

            step.durationWeight    = ArrowInfo::Settings::durationFromDelta(connectionInfo, deltaX, deltaY);
            previousDurationWeight = step.durationWeight;
        }
        else if (danglingArrow.isValid()) {
            step.durationWeight = ArrowInfo::Settings::durationFromDelta(ArrowBindingOps::getArrowInfo(danglingArrow),
                                                                         danglingArrow.getProperty(KitUI::CanvasIdentifiers::ArrowTipX),
                                                                         danglingArrow.getProperty(KitUI::CanvasIdentifiers::ArrowTipY));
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
