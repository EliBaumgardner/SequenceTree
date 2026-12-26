module SequenceTree.Editor;

NotePreviewGestures::NotePreviewGestures(NodeCanvas& nodeCanvas, TraversalSession& traversalSession, TraversalState& traversalState)
    : nodeCanvas      (nodeCanvas),
      traversalSession(traversalSession),
      traversalState  (traversalState)
{
    keepsStandardEditing = true;
}

bool NotePreviewGestures::respondToToolMouse(const juce::MouseEvent& event, MouseAction action)
{
    const Node* const clickedNode = dynamic_cast<const Node*>(event.eventComponent);

    const bool isOptionClick = event.mods.isAltDown() && event.mods.isLeftButtonDown();
    const bool startsPreview = action == MouseAction::Down && isOptionClick && clickedNode != nullptr;

    const int previewCount = count.getValue();

    const TraversalInfo::Settings settings = traversalState.settingsFor({ traversalId, 0 });

    if (! startsPreview) {
        return false;
    }

    const NodeInfo::Id previewNodeId { clickedNode->nodeId };

    traversalSession.previewRequests.push({ EditorCommands::Preview::Kind::Start, previewNodeId, previewCount, settings, repeat });

    return true;
}

void NotePreviewGestures::switchTool(juce::Component& canvas, ToolSwitch toolSwitch)
{
    const bool selected = toolSwitch == ToolSwitch::Selected;

    traversalSession.previewToolActive.store(selected);

    if (selected) {
        canvas.setMouseCursor(KitUI::drawnCursor(previewCursorSize, drawQuaver));

        nodeCanvas.playbackOverlay.pauseAllProgress();
        nodeCanvas.playbackOverlay.hideLiveTrails(true);

        return;
    }

    if (! traversalSession.previewRequests.push({ .kind = EditorCommands::Preview::Kind::Stop })) {
        traversalSession.previewStopOwed.store(true);
    }

    canvas.setMouseCursor(juce::MouseCursor::NormalCursor);

    nodeCanvas.playbackOverlay.hideLiveTrails(false);

    if (nodeCanvas.playbackOverlay.playbackActive) {
        nodeCanvas.playbackOverlay.resumeAllProgress();
    }
}

void NotePreviewGestures::toggleRepeat()
{
    const bool toggled = ! repeat;

    if (traversalSession.previewRequests.push({ .kind = EditorCommands::Preview::Kind::SetRepeat, .repeat = toggled })) {
        repeat = toggled;
    }
}

void NotePreviewGestures::drawQuaver(juce::Graphics& graphics, juce::Rectangle<int> area)
{
    const juce::Rectangle<float> square = area.toFloat().reduced(1.0f);

    const float side          = square.getWidth();

    const float headX         = square.getX() + side * 0.34f;
    const float headY         = square.getBottom() - side * 0.2f;

    const float headWidth     = side * 0.44f;
    const float headHeight    = side * 0.3f;
    const float headTilt      = -0.35f;

    const float stemX         = headX + side * 0.19f;
    const float stemTopY      = square.getY() + side * 0.04f;
    const float stemBottomY   = headY - side * 0.04f;
    const float stemThickness = juce::jmax(1.0f, side * 0.08f);

    const juce::Point<float> flagStart          { stemX, stemTopY };
    const juce::Point<float> flagOuterControl   { stemX + side * 0.08f, stemTopY + side * 0.18f };
    const juce::Point<float> flagOuterBulge     { stemX + side * 0.36f, stemTopY + side * 0.24f };
    const juce::Point<float> flagTip            { stemX + side * 0.26f, stemTopY + side * 0.56f };
    const juce::Point<float> flagInnerControl   { stemX + side * 0.28f, stemTopY + side * 0.34f };
    const juce::Point<float> flagInnerBulge     { stemX + side * 0.12f, stemTopY + side * 0.3f };
    const juce::Point<float> flagJoin           { stemX, stemTopY + side * 0.26f };

    const juce::Rectangle<float> headBounds = juce::Rectangle<float>(headWidth, headHeight).withCentre({ headX, headY });

    const juce::Line<float> stemLine { stemX, stemBottomY, stemX, stemTopY };

    juce::Path head;
    juce::Path stem;
    juce::Path flag;

    head.addEllipse(headBounds);
    head.applyTransform(juce::AffineTransform::rotation(headTilt, headX, headY));

    graphics.fillPath(head);

    stem.addLineSegment(stemLine, stemThickness);

    graphics.fillPath(stem);

    flag.startNewSubPath(flagStart);
    flag.cubicTo(flagOuterControl, flagOuterBulge, flagTip);
    flag.cubicTo(flagInnerControl, flagInnerBulge, flagJoin);
    flag.closeSubPath();

    graphics.fillPath(flag);
}
