module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

NodeArrowCanvas::NodeArrowCanvas(KitUI::CanvasDocument& document) : KitUI::EditCanvas(document)
{
}

void NodeArrowCanvas::treePropertyChanged(const juce::ValueTree& tree, const juce::Identifier& propertyIdentifier)
{
    if (propertyIdentifier == ValueTreeIdentifiers::Radius) {
        asyncUpdates.push_back({ .type = AsyncUpdateType::NodeMoved, .nodeId = tree.getProperty(KitUI::CanvasIdentifiers::Id) });
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::MidiPitch
        || propertyIdentifier == ValueTreeIdentifiers::MidiVelocity) {
        asyncUpdates.push_back({ .type   = AsyncUpdateType::ValueChanged,
                                 .nodeId = tree.getParent().getParent().getProperty(KitUI::CanvasIdentifiers::Id) });
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::NodeColour || propertyIdentifier == ValueTreeIdentifiers::OrnamentUid) {
        asyncUpdates.push_back({ .type     = AsyncUpdateType::PropertyChanged,
                                 .nodeId   = tree.getProperty(KitUI::CanvasIdentifiers::Id),
                                 .property = propertyIdentifier });
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::ArrowDuration || propertyIdentifier == ValueTreeIdentifiers::ArrowDurationRatio) {
        asyncUpdates.push_back({ .type     = AsyncUpdateType::PropertyChanged,
                                 .nodeId   = tree.getParent().getParent().getProperty(KitUI::CanvasIdentifiers::Id),
                                 .property = propertyIdentifier });
    }
    else if (propertyIdentifier == ValueTreeIdentifiers::ArrowType
        || propertyIdentifier == ValueTreeIdentifiers::ArrowSync
        || propertyIdentifier == ValueTreeIdentifiers::ArrowXBinding
        || propertyIdentifier == ValueTreeIdentifiers::ArrowYBinding
        || propertyIdentifier == ValueTreeIdentifiers::ArrowXMillisecondsPerSpace
        || propertyIdentifier == ValueTreeIdentifiers::ArrowYMillisecondsPerSpace
        || propertyIdentifier == ValueTreeIdentifiers::ArrowXSemitonesPerSpace
        || propertyIdentifier == ValueTreeIdentifiers::ArrowYSemitonesPerSpace) {
        asyncUpdates.push_back({ .type        = AsyncUpdateType::ArrowInfoChanged,
                                 .nodeId      = tree.getParent().getParent().getProperty(KitUI::CanvasIdentifiers::Id),
                                 .childNodeId = tree.getProperty(KitUI::CanvasIdentifiers::Id) });
    }
}

juce::String NodeArrowCanvas::getTooltip()
{
    const juce::Point<float> mousePoint = getMouseXYRelative().toFloat().transformedBy(modelTransform);

    Arrow* arrow = static_cast<Arrow*>(hitTester.danglingHeadNear(mousePoint, KitUI::ArrowGestures::danglingArrowGrabRadius));

    if (arrow == nullptr) {
        arrow = static_cast<Arrow*>(hitTester.arrowHeadNear(mousePoint, KitUI::ArrowGestures::arrowHeadGrabRadius));
    }

    if (arrow == nullptr) {
        arrow = static_cast<Arrow*>(hitTester.arrowNear(mousePoint, KitUI::ArrowGestures::arrowHoverRadius));
    }

    if (arrow == nullptr) {
        return {};
    }

    if (arrow->isDangling()) {
        return "Dangling arrow";
    }

    if (arrow->isTraversalArrow()) {
        return "Traversal arrow";
    }

    if (arrow->isSyncArrow()) {
        return "Synced arrow";
    }

    return "Arrow";
}

std::unique_ptr<KitUI::CanvasArrow> NodeArrowCanvas::makeArrow(KitUI::CanvasNode* startNode, KitUI::CanvasNode* endNode)
{
    return std::make_unique<Arrow>(startNode, endNode, document.undoManager);
}

std::unique_ptr<KitUI::CanvasArrow> NodeArrowCanvas::makeDanglingArrow(KitUI::CanvasNode* startNode, juce::Point<int> tipOffset)
{
    return std::make_unique<Arrow>(startNode, tipOffset, document.undoManager);
}
