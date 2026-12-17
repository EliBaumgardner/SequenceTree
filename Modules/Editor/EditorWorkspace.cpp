module;

#include <cstddef>
#include <functional>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

EditorWorkspace::EditorWorkspace(SequenceTreeAudioProcessor& processor, ArsNovaUI::CustomLookAndFeel& lookAndFeel)
    : graphDocument      (processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings),
      nodeCanvas         (graphDocument, processor.bridge, processor.document.ornamentLibraries, lookAndFeel),
      notePreviewGestures(nodeCanvas, processor.playback.traversalSession, graphDocument.graphState.traversals),
      nodeController     (nodeCanvas, graphDocument, notePreviewGestures, processor.document.ornamentLibraries, processor.document.clipboard),
      traversalMenu      (notePreviewGestures, graphDocument.graphState, processor.document.colourPresets, graphDocument.undoManager),
      nodeMenu           (nodeCanvas.nodeManager, graphDocument.graphState, processor.document.colourPresets, graphDocument.undoManager),
      titleBar           (processor, nodeCanvas, nodeController, graphDocument, notePreviewGestures),
      bottomBar          (nodeCanvas, graphDocument, processor.document.colourPresets, processor.document.ornamentLibraries)
{
    titleBar.onDisplayModeChanged = [this](Node::DisplayMode mode) { bottomBar.applyDisplayMode(mode); };
    port.onTransformChanged       = [this](const juce::AffineTransform& transform, float zoom) { nodeCanvas.applyViewTransform(transform, zoom); };

    nodeCanvas.onActiveToolChanged = [this](NodeCanvas::CanvasTool tool) {
        const bool previewSelected = tool == NodeCanvas::CanvasTool::NotePreview;

        titleBar.quaverTool->setSelected(previewSelected);

        bottomBar.applyActiveTool(tool);
    };

    addAndMakeVisible(port);
    addAndMakeVisible(canvasFrame);
    addAndMakeVisible(menuArea);
    addAndMakeVisible(titleBar);
    addAndMakeVisible(bottomBar);
}

void EditorWorkspace::layout()
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const int barHeight    = ArsNovaUI::Theme::barHeight;
    const int barRowHeight = MenuArea::stripHeight + barCanvasGap;

    const int panelSpacing = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int menuBarWidth = juce::roundToInt(barHeight * MenuArea::menuBarWidthRatio);
    const int resizerWidth = juce::roundToInt(barHeight * MenuArea::resizerWidthRatio);

    const int fullMenuWidth = menuBarWidth + resizerWidth + ArsNovaUI::Theme::menuContentWidth + panelSpacing * 2;

    const auto windowArea = getLocalBounds().reduced(ArsNovaUI::Theme::windowGutter);

    auto bounds = windowArea;

    menuWidth = juce::jlimit(minimumMenuWidth, fullMenuWidth, menuWidth);

    const int menuColumnWidth = menuWidth + ArsNovaUI::Theme::windowGutter;

    const auto menuAreaBounds = bounds.removeFromLeft(menuColumnWidth).withTrimmedRight(ArsNovaUI::Theme::windowGutter);
    const auto titleArea      = bounds.removeFromTop(barRowHeight).withTrimmedBottom(barCanvasGap);
    const auto bottomArea     = bounds.removeFromBottom(barRowHeight).withTrimmedTop(barCanvasGap);

    canvasFrame.canvasArea = bounds;

    menuArea   .setBounds(menuAreaBounds);
    titleBar   .setBounds(titleArea);
    bottomBar  .setBounds(bottomArea);
    port       .setBounds(windowArea);
    canvasFrame.setBounds(getLocalBounds());

    lookAndFeel.unfrostedArea = nodeCanvas.getLocalArea(this, bounds);
}
