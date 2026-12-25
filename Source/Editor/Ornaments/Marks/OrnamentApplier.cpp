module SequenceTree.Editor;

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

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    properties.ornamentUid.setValue(activeUid, edit);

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
    KitUI::ContextMenu menu;

    if (! event.mods.isRightButtonDown()) {
        return;
    }

    if (event.mods.isShiftDown()) {
        NodeProperties properties(ornamentedNode);

        const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

        properties.ornamentUid.resetToDefault(edit);

        return;
    }

    menu.addItem("delete ornament", KitUI::ContextMenu::ItemKind::Action, [this, ornamentedNode]() mutable {
        NodeProperties properties(ornamentedNode);

        const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

        properties.ornamentUid.resetToDefault(edit);
    });

    menu.show(markView);
}
