module;

#include <cstddef>
#include <functional>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

OrnamentApplier::OrnamentApplier(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager)
    : ornamentLibraries(ornamentLibraries),
      undoManager      (undoManager)
{
}

bool OrnamentApplier::respondToToolMouse(const juce::MouseEvent& event, MouseAction action)
{
    Node* const clickedNode = dynamic_cast<Node*>(event.eventComponent);

    const juce::String activeUid = ornamentLibraries.activeOrnamentUid;

    const bool activeIsComplete = OrnamentFigure::isComplete(ornamentLibraries.findOrnament(activeUid));
    const bool isMarkClick      = dynamic_cast<OrnamentMarkView*>(event.eventComponent) != nullptr;
    const bool isPlainLeftClick = event.mods.isLeftButtonDown() && ! event.mods.isAnyModifierKeyDown();

    if (action != MouseAction::Down || isMarkClick || ! isPlainLeftClick) {
        return false;
    }

    if (clickedNode == nullptr) {
        if (onDismiss) {
            onDismiss();
        }

        return true;
    }

    const bool playsNotes = NodeInfo::kindTraits[clickedNode->nodeType].playsNotes;

    if (! playsNotes || ! activeIsComplete) {
        return true;
    }

    NodeProperties properties(clickedNode->nodeValueTree);

    undoManager.beginNewTransaction();

    properties.ornamentUid.setValue(activeUid, &undoManager);

    return true;
}

void OrnamentApplier::switchTool(juce::Component& canvas, ToolSwitch toolSwitch)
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
