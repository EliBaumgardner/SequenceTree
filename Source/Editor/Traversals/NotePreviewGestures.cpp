module;

#include <juce_graphics/juce_graphics.h>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import std;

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
        canvas.setMouseCursor(previewCursor());

        nodeCanvas.pauseAllProgress();
        nodeCanvas.hideLiveTrails(true);

        return;
    }

    traversalSession.previewRequests.push({ EditorCommands::Preview::Kind::Stop });

    canvas.setMouseCursor(juce::MouseCursor::NormalCursor);

    nodeCanvas.hideLiveTrails(false);

    if (nodeCanvas.playbackActive) {
        nodeCanvas.resumeAllProgress();
    }
}

void NotePreviewGestures::toggleRepeat()
{
    repeat = ! repeat;

    traversalSession.previewRequests.push({ .kind = EditorCommands::Preview::Kind::SetRepeat, .repeat = repeat });
}

juce::MouseCursor NotePreviewGestures::previewCursor() const
{
    juce::Image cursorImage(juce::Image::ARGB, previewCursorSize, previewCursorSize, true);

    juce::Graphics cursorGraphics(cursorImage);

    const auto square = cursorImage.getBounds().toFloat().reduced(1.0f);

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

    const int hotspot = previewCursorSize / 2;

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

    cursorGraphics.setColour(juce::Colours::black);

    head.addEllipse(headBounds);
    head.applyTransform(juce::AffineTransform::rotation(headTilt, headX, headY));

    cursorGraphics.fillPath(head);

    stem.addLineSegment(stemLine, stemThickness);

    cursorGraphics.fillPath(stem);

    flag.startNewSubPath(flagStart);
    flag.cubicTo(flagOuterControl, flagOuterBulge, flagTip);
    flag.cubicTo(flagInnerControl, flagInnerBulge, flagJoin);
    flag.closeSubPath();

    cursorGraphics.fillPath(flag);

    return juce::MouseCursor(cursorImage, hotspot, hotspot);
}
