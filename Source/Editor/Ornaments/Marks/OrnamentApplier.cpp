#include "OrnamentApplier.h"
#include "OrnamentMarkView.h"
#include "Processor/Document/TypedProperties.h"
#include "Editor/Canvas/NodeCanvas.h"
#include <ArsNovaUI/Menus/ContextMenu.h>
#include "Editor/Nodes/Node.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/OrnamentFigure.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

OrnamentApplier::OrnamentApplier(NodeCanvas& nodeCanvas, OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager)
    : nodeCanvas       (nodeCanvas),
      ornamentLibraries(ornamentLibraries),
      undoManager      (undoManager)
{
}

bool OrnamentApplier::respondToToolMouse(const juce::MouseEvent& event, MouseAction action)
{
    Node* const clickedNode = dynamic_cast<Node*>(event.eventComponent);

    const juce::String activeUid = ornamentLibraries.activeOrnamentUid;

    const OrnamentStatus status = OrnamentFigure::statusOf(ornamentLibraries.findOrnament(activeUid));

    const bool isMarkClick      = dynamic_cast<OrnamentMarkView*>(event.eventComponent) != nullptr;
    const bool isPlainLeftClick = event.mods.isLeftButtonDown() && ! event.mods.isAnyModifierKeyDown();

    if (action != MouseAction::Down || isMarkClick || ! isPlainLeftClick) {
        return false;
    }

    if (clickedNode == nullptr) {
        nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);

        return true;
    }

    const bool playsNotes = NodeInfo::kindTraits[static_cast<int>(clickedNode->nodeType)].playsNotes;

    if (! playsNotes || status == OrnamentStatus::Draft) {
        return true;
    }

    NodeProperties properties(clickedNode->nodeValueTree);

    undoManager.beginNewTransaction();

    properties.ornamentUid.setValue(activeUid, &undoManager);

    return true;
}

void OrnamentApplier::switchTool(NodeCanvas& canvas, ToolSwitch toolSwitch)
{
    juce::MouseCursor toolCursor = juce::MouseCursor::CrosshairCursor;

    if (toolSwitch == ToolSwitch::Left) {
        toolCursor = juce::MouseCursor::NormalCursor;
    }

    canvas.setMouseCursor(toolCursor);
}

void OrnamentApplier::respondToMarkClick(const juce::MouseEvent& event, OrnamentMarkView& markView)
{
    juce::ValueTree        ornamentedNode = markView.nodeValueTree;
    ArsNovaUI::ContextMenu menu;

    if (! event.mods.isRightButtonDown()) {
        return;
    }

    if (event.mods.isShiftDown()) {
        NodeProperties properties(ornamentedNode);

        undoManager.beginNewTransaction();

        properties.ornamentUid.resetToDefault(&undoManager);

        return;
    }

    menu.addItem("delete ornament", ArsNovaUI::ContextMenu::ItemKind::Action, [this, ornamentedNode]() mutable {
        NodeProperties properties(ornamentedNode);

        undoManager.beginNewTransaction();

        properties.ornamentUid.resetToDefault(&undoManager);
    });

    menu.show(markView);
}
