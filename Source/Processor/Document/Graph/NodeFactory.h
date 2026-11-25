#pragma once

#include <juce_graphics/juce_graphics.h>
#include "GraphState.h"
#include "Core/Model/ArrowInfo.h"

#include <span>

/*
    The functions that create nodes and arrows with the values they start with, so every gesture,
    paste and test creates them the same way. A new root starts with a default note and traversal; a
    new child copies its parent's limits and notes. What a drag makes depends on the creation mode
    and on the parent. A new arrow takes the bottom bar's settings, becoming a traversal arrow only
    between two trees and dropping pitch when it leads to an alternative.

    GraphDocument, EncapsulationGestures, Clipboard and the tests use it, each inside its caller's
    undo step. It writes only the graph; the canvas and the audio model react to the changes.
*/

enum class NodeCreationMode { Node, Modulator, TraversalFlag };

class NodeFactory
{
public:

    NodeFactory(GraphState& state, juce::UndoManager* undoManager);

    void createRootNode(const NodeInfo::Position& nodePosition);

    void createDanglingArrow (juce::ValueTree nodeTree, const juce::Point<int>& tipOffset, ArrowInfo::Settings arrowInfo);
    void setDanglingArrowTip (juce::ValueTree arrowTree, const juce::Point<int>& tipOffset);
    void destroyDanglingArrow(juce::ValueTree arrowTree);

    void applyArrowInfo(int parentNodeId, int childNodeId, ArrowInfo::Settings arrowInfo, ArrowInfo::Type rootConnectionType);

    juce::ValueTree create(NodeCreationMode mode, int parentNodeId, bool makeAlternative, const NodeInfo::Position& position);

    juce::ValueTree createNode             (int parentNodeId, const juce::Identifier& nodeType, const NodeInfo::Position& nodePosition);
    juce::ValueTree createTraversalFlagNode(int parentNodeId, const NodeInfo::Position& nodePosition);
    juce::ValueTree createEncapsulator     (std::span<const int> memberNodeIds);
    juce::ValueTree createModulatorNode    (NodeInfo::Kind kind, int parentNodeId, const NodeInfo::Position& nodePosition);

private:

    void setDefaultNodeNote (int nodeId);
    void setDefaultTraversal(int nodeId);

    void inheritFromParent(int parentNodeId, int newNodeId, juce::ValueTree newNode);

    void swapBindingsForAlternative(ArrowInfo::Settings& arrowInfo, const juce::ValueTree& newArrow) const;

    GraphState& state;

    juce::UndoManager* undoManager;
};
