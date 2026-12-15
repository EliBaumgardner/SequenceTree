#include "ArrowMenu.h"
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include "Arrow.h"
#include "ArrowTraversalGate.h"
#include <ArsNovaUI/OwnedWindows.h>
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

ArrowMenu::ArrowMenu(juce::Component& nodeCanvas, GraphState& graphState, juce::UndoManager& undoManager)
    : nodeCanvas (nodeCanvas),
      graphState (graphState),
      undoManager(undoManager)
{
}

ArrowMenu::~ArrowMenu()
{
    ArsNovaUI::OwnedWindows::release(traversalGateLauncher);
}

void ArrowMenu::showArrowContextMenu(Arrow* arrow)
{
    ArsNovaUI::ContextMenu menu;

    if (arrow == nullptr) {
        return;
    }

    menu.addItem("edit allowed traversals", ArsNovaUI::ContextMenu::ItemKind::Action, [this, arrow]() {
        juce::ValueTree connection = connectionTreeFor(arrow);

        if (! connection.isValid()) {
            return;
        }

        ArsNovaUI::OwnedWindows::show(traversalGateLauncher, nodeCanvas, [this, connection]() {
            auto content = std::make_unique<ArrowTraversalGate>(ArsNovaUI::CustomLookAndFeel::get(nodeCanvas), graphState, undoManager, connection);

            content->setSize(ArsNovaUI::Theme::menuContentWidth, content->getIdealHeight());

            return content;
        });
    });

    if (connectsToModulatorRoot(arrow)) {
        menu.addItem("sync", ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, arrow]() {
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
    juce::ValueTree ownerChildren = ownerTree.getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);

    return ownerChildren.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, childNodeId);
}
