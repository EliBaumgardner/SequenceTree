module;

#include <juce_graphics/juce_graphics.h>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import std;

AudioCommandDrainer::AudioCommandDrainer(NodeCanvas& nodeCanvas, AudioUIBridge& bridge, GraphState& graphState)
    : nodeCanvas(nodeCanvas),
      bridge    (bridge),
      graphState(graphState)
{
    bridge.highlights.drain([](const BridgeCommands::HighlightCommand&) {});
    bridge.arrows    .drain([](const BridgeCommands::ArrowCommand&)     {});

    bridge.highlights.overflowed.store(false);
    bridge.arrows.overflowed.store(false);
}

void AudioCommandDrainer::drainAll()
{
    const bool droppedHighlights = bridge.highlights.overflowed.exchange(false);
    const bool droppedArrows     = bridge.arrows.overflowed    .exchange(false);
    const bool droppedCounts     = bridge.counts.overflowed    .exchange(false);

    const bool streamBroken      = droppedHighlights || droppedArrows;

    if (streamBroken) {
        bridge.highlights.drain([](const BridgeCommands::HighlightCommand&) {});
        bridge.arrows    .drain([](const BridgeCommands::ArrowCommand&)     {});

        nodeCanvas.clearHighlights();
        nodeCanvas.resetAllProgress();
        nodeCanvas.encapsulationView.syncHighlights();
    }
    else {
        drainHighlights();
        drainArrows();
    }

    if (droppedCounts) {
        bridge.counts.drain([](const BridgeCommands::CountCommand&) {});
    }
    else {
        drainCounts();
    }
}

void AudioCommandDrainer::drainHighlights()
{
    bridge.highlights.drain([this](const BridgeCommands::HighlightCommand& command) {
        const int canvasNodeId = std::to_underlying(command.nodeId);

        if (command.kind == BridgeCommands::HighlightKind::ClearEveryNode) {
            nodeCanvas.clearHighlights();
            return;
        }

        Node* const node = static_cast<Node*>(nodeCanvas.nodeManager.find(canvasNodeId));

        if (node == nullptr) {
            return;
        }

        const bool   shouldHighlight = command.kind == BridgeCommands::HighlightKind::Show;
        juce::Colour highlightColour = juce::Colours::white;

        if (shouldHighlight) {
            highlightColour = getTraversalColour(command.traversalId);
        }

        node->setHighlightVisual(command.runId, shouldHighlight, highlightColour);
    });

    nodeCanvas.encapsulationView.syncHighlights();
}

void AudioCommandDrainer::drainArrows()
{
    bridge.arrows.drain([this](const BridgeCommands::ArrowCommand& command) {
        const int canvasParentId = std::to_underlying(command.parentNodeId);

        const NodeInfo::Id*                  const childId  = std::get_if<NodeInfo::Id>(&command.target);
        const BridgeCommands::DanglingArrow* const dangling = std::get_if<BridgeCommands::DanglingArrow>(&command.target);

        int canvasArrowKey = 0;

        if (command.kind == BridgeCommands::ArrowKind::EveryTrailReset) {
            nodeCanvas.resetAllProgress();
            return;
        }

        if (command.kind == BridgeCommands::ArrowKind::TrailReset) {
            nodeCanvas.resetTrail(command.trailId);
            return;
        }

        ArsNovaUI::CanvasNode* const parentNode = nodeCanvas.nodeManager.find(canvasParentId);

        if (parentNode == nullptr) {
            return;
        }

        if (childId != nullptr) {
            canvasArrowKey = std::to_underlying(*childId);
        }

        if (dangling != nullptr) {
            canvasArrowKey = -(static_cast<int>(dangling->index) + 1);
        }

        const juce::Colour progressColour = getTraversalColour(command.traversalId);
        const bool         isConnection   = command.kind == BridgeCommands::ArrowKind::Connection;
        const auto         arrowRange     = parentNode->nodeArrows.equal_range(canvasArrowKey);

        for (auto entry = arrowRange.first; entry != arrowRange.second; ++entry) {
            Arrow* const arrow = static_cast<Arrow*>(entry->second);

            if (arrow == nullptr) {
                continue;
            }

            const Node* const startNode = static_cast<const Node*>(arrow->startNode);
            const Node* const endNode   = static_cast<const Node*>(arrow->endNode);

            const bool startsAtFlag = startNode != nullptr && startNode->nodeType == NodeInfo::Kind::TraversalFlag;
            const bool endsAtFlag   = endNode   != nullptr && endNode->nodeType   == NodeInfo::Kind::TraversalFlag;

            if (startsAtFlag || endsAtFlag) {
                continue;
            }

            arrow->startProgress(command.trailId, command.durationMs, command.elapsedMs, progressColour, isConnection, command.source);
        }
    });
}

void AudioCommandDrainer::drainCounts()
{
    bridge.counts.drain([this](const BridgeCommands::CountCommand& command) {
        const int canvasNodeId = std::to_underlying(command.nodeId);

        Node* const node = static_cast<Node*>(nodeCanvas.nodeManager.find(canvasNodeId));

        if (node == nullptr) {
            return;
        }

        node->displayCurrentCount = command.currentCount;
        node->displayCountLimit   = juce::jmax(1, command.countLimit);

        node->repaint();
    });
}

juce::Colour AudioCommandDrainer::getTraversalColour(std::optional<int> traversalId) const
{
    juce::ValueTree traversalData;

    if (traversalId.has_value()) {
        traversalData = graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, *traversalId);
    }

    if (!traversalData.isValid()) {
        return juce::Colours::white;
    }

    const TraversalProperties traversal(traversalData);

    const juce::String colourString = traversal.colour;

    if (colourString.isEmpty()) {
        return juce::Colours::white;
    }

    return juce::Colour::fromString(colourString);
}
