module SequenceTree.Editor;

OrnamentFigureController::OrnamentFigureController(OrnamentCanvas& ornamentCanvas, FigureDocument& figureDocument, OrnamentLibraries& ornamentLibraries)
    : KitUI::CanvasController(ornamentCanvas, figureDocument),
      ornamentCanvas         (ornamentCanvas),
      figureDocument         (figureDocument),
      ornamentLibraries      (ornamentLibraries),
      undoManager            (figureDocument.undoManager)
{
}

void OrnamentFigureController::mouseDown(const juce::MouseEvent& event)
{
    const juce::Point<int> point = event.getEventRelativeTo(&ornamentCanvas).position.transformedBy(ornamentCanvas.modelTransform).roundToInt();

    Node* const node = dynamic_cast<Node*>(event.eventComponent);

    pressPickedHost = false;

    if (! figureDocument.ornament.isValid()) {
        return;
    }

    if (clickMode == ClickMode::PickHost) {
        pressPickedHost = true;

        if (node != nullptr && ! event.mods.isRightButtonDown()) {
            const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

            OrnamentFigure::toggleHost(figureDocument.ornament, node->nodeId, edit);
        }

        switchClickMode(ClickMode::Build);

        return;
    }

    if (event.eventComponent == &ornamentCanvas && event.mods.isShiftDown() && event.mods.isLeftButtonDown()) {
        undoManager.beginNewTransaction();

        figureDocument.addRootNode(ornamentCanvas.snapPointToGrid(point));

        return;
    }

    KitUI::CanvasController::mouseDown(event);
}

void OrnamentFigureController::mouseUp(const juce::MouseEvent& event)
{
    if (pressPickedHost) {
        pressPickedHost = false;

        return;
    }

    KitUI::CanvasController::mouseUp(event);
}

void OrnamentFigureController::switchClickMode(ClickMode mode)
{
    clickMode = mode;

    if (mode == ClickMode::PickHost) {
        const juce::MouseCursor hostRing = KitUI::drawnCursor(hostCursorSize, [](juce::Graphics& graphics, juce::Rectangle<int> area) {
            const float ringThickness = 1.5f;

            graphics.drawEllipse(area.toFloat().reduced(1.0f), ringThickness);
        });

        arrowGestures.setArrowMode(false);

        ornamentCanvas.setMouseCursor(hostRing);
    }
    else {
        ornamentCanvas.setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    if (onClickModeChanged != nullptr) {
        onClickModeChanged();
    }

    if (onArrowModeChanged != nullptr) {
        onArrowModeChanged();
    }
}

void OrnamentFigureController::setArrowMode(bool enabled)
{
    if (arrowGestures.arrowMode == enabled) {
        return;
    }

    arrowGestures.setArrowMode(enabled);

    if (enabled && clickMode == ClickMode::PickHost) {
        switchClickMode(ClickMode::Build);

        return;
    }

    if (onArrowModeChanged != nullptr) {
        onArrowModeChanged();
    }
}