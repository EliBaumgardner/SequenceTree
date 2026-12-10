#include "ArrowMenu.h"
#include "Editor/Canvas/GraphDocument.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Nodes/Node.h"
#include "Editor/Nodes/Arrow.h"
#include "AllowedTraversalsMenu.h"
#include "Editor/OwnedWindows.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

ArrowMenu::ArrowMenu(NodeCanvas& nodeCanvas, GraphDocument& graphDocument)
    : nodeCanvas   (nodeCanvas),
      graphDocument(graphDocument)
{
}

ArrowMenu::~ArrowMenu()
{
    OwnedWindows::release(allowedTraversalsLauncher);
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

        OwnedWindows::show(allowedTraversalsLauncher, nodeCanvas, [this, connection]() {
            auto content = std::make_unique<AllowedTraversalsMenu>(ArsNovaUI::CustomLookAndFeel::get(nodeCanvas), graphDocument.graphState, graphDocument.undoManager, connection);

            content->setSize(ArsNovaUI::Theme::menuContentWidth, content->getIdealHeight());

            return content;
        });
    });

    menu.addItem("traversal arrow", ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, arrow]() {
        if (arrow->isTraversalArrow()) {
            setArrowType(arrow, ArrowInfo::Type::Node);
            return;
        }

        setArrowType(arrow, ArrowInfo::Type::Traversal);
    }, canBeTraversalArrow(arrow), arrow->isTraversalArrow());

    if (connectsToModulatorRoot(arrow)) {
        menu.addItem("sync", ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, arrow]() {
            setArrowSync(arrow, ! arrow->isSyncArrow());
        }, true, arrow->isSyncArrow());
    }

    menu.show(*arrow);
}

void ArrowMenu::setArrowType(const Arrow* arrow, ArrowInfo::Type arrowType)
{
    if (! canBeTraversalArrow(arrow)) {
        return;
    }

    const auto [ownerNodeId, childNodeId] = graphDocument.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    const juce::ValueTree connection = graphDocument.graphState.getConnection(ownerNodeId, childNodeId);

    ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(connection);
    arrowInfo.type                = arrowType;

    graphDocument.undoManager.beginNewTransaction();

    ArrowBindingOps::setArrowInfo(connection, arrowInfo, &graphDocument.undoManager);
}

void ArrowMenu::setArrowSync(const Arrow* arrow, bool shouldSync)
{
    if (! connectsToModulatorRoot(arrow)) {
        return;
    }

    const auto [ownerNodeId, childNodeId] = graphDocument.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    const juce::ValueTree connection = graphDocument.graphState.getConnection(ownerNodeId, childNodeId);

    ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(connection);
    arrowInfo.isSynced            = shouldSync;

    graphDocument.undoManager.beginNewTransaction();

    ArrowBindingOps::setArrowInfo(connection, arrowInfo, &graphDocument.undoManager);
}

bool ArrowMenu::canBeTraversalArrow(const Arrow* arrow) const
{
    if (arrow == nullptr || arrow->startNode == nullptr || arrow->endNode == nullptr) {
        return false;
    }

    const auto [ownerNodeId, childNodeId] = graphDocument.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    return graphDocument.graphState.connectsToOtherTreeRoot(ownerNodeId, childNodeId);
}

bool ArrowMenu::connectsToModulatorRoot(const Arrow* arrow) const
{
    if (arrow == nullptr || arrow->startNode == nullptr || arrow->endNode == nullptr) {
        return false;
    }

    const auto [ownerNodeId, childNodeId] = graphDocument.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    const juce::ValueTree childTree = graphDocument.graphState.getNode(childNodeId);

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

    const auto [ownerNodeId, childNodeId] = graphDocument.ownershipOf(arrow->startNode->nodeId, arrow->endNode->nodeId);

    juce::ValueTree ownerTree     = graphDocument.graphState.getNode(ownerNodeId);
    juce::ValueTree ownerChildren = ownerTree.getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);

    return ownerChildren.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, childNodeId);
}
