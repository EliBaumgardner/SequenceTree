module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

ArrowMenu::ArrowMenu(juce::Component& nodeCanvas, GraphState& graphState, juce::UndoManager& undoManager)
    : nodeCanvas (nodeCanvas),
      graphState (graphState),
      undoManager(undoManager)
{
}

ArrowMenu::~ArrowMenu()
{
    KitUI::OwnedWindows::release(traversalGateLauncher);
}

void ArrowMenu::showArrowContextMenu(Arrow* arrow)
{
    KitUI::ContextMenu menu;

    if (arrow == nullptr) {
        return;
    }

    menu.addItem("edit allowed traversals", KitUI::ContextMenu::ItemKind::Action, [this, arrow]() {
        juce::ValueTree connection = connectionTreeFor(arrow);

        if (! connection.isValid()) {
            return;
        }

        KitUI::OwnedWindows::show(traversalGateLauncher, nodeCanvas, [this, connection]() {
            auto content = std::make_unique<ArrowTraversalGate>(KitUI::CustomLookAndFeel::get(nodeCanvas), graphState, undoManager, connection);

            content->setSize(KitUI::Theme::menuContentWidth, content->getIdealHeight());

            return content;
        });
    });

    if (connectsToModulatorRoot(arrow)) {
        menu.addItem("sync", KitUI::ContextMenu::ItemKind::Toggle, [this, arrow]() {
            setArrowSync(arrow, ! arrow->isSyncArrow());
        }, true, arrow->isSyncArrow());
    }

    menu.show(*arrow);
}

void ArrowMenu::setArrowSync(const Arrow* arrow, bool shouldSync)
{
    if (! connectsToModulatorRoot(arrow)) {
        return;
    }

    const auto [ownerNodeId, childNodeId] = graphState.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    const juce::ValueTree connection = graphState.getConnection(ownerNodeId, childNodeId);

    ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(connection);

    arrowInfo.isSynced = shouldSync;

    undoManager.beginNewTransaction();

    ArrowBindingOps::setArrowInfo(connection, arrowInfo, &undoManager);
}

bool ArrowMenu::connectsToModulatorRoot(const Arrow* arrow) const
{
    if (arrow == nullptr || arrow->startNode == nullptr || arrow->endNode == nullptr) {
        return false;
    }

    const auto [ownerNodeId, childNodeId] = graphState.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    const juce::ValueTree childTree = graphState.getNode(childNodeId);

    return GraphState::kindOf(childTree) == NodeInfo::Kind::ModulatorRoot;
}

juce::ValueTree ArrowMenu::connectionTreeFor(const Arrow* arrow) const
{
    if (arrow == nullptr || arrow->startNode == nullptr) {
        return {};
    }

    if (arrow->isDangling()) {
        return arrow->arrowTree;
    }

    const auto [ownerNodeId, childNodeId] = graphState.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    juce::ValueTree ownerTree     = graphState.getNode(ownerNodeId);
    juce::ValueTree ownerChildren = ownerTree.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    return ownerChildren.getChildWithProperty(KitUI::CanvasIdentifiers::Id, childNodeId);
}
