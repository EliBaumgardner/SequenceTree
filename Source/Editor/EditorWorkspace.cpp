module SequenceTree.Editor;

EditorWorkspace::EditorWorkspace(SequenceTreeAudioProcessor& processor, KitUI::CustomLookAndFeel& lookAndFeel)
    : graphDocument      (processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings),
      nodeCanvas         (graphDocument, processor.bridge, processor.document.ornamentLibraries, lookAndFeel),
      notePreviewGestures(nodeCanvas, processor.playback.traversalSession, graphDocument.graphState.traversals),
      nodeController     (nodeCanvas, graphDocument, notePreviewGestures, processor.document.ornamentLibraries, processor.document.clipboard),
      traversalMenu      (notePreviewGestures, graphDocument.graphState, processor.document.colourPresets, graphDocument.undoManager),
      nodeMenu           (nodeCanvas.nodeManager, graphDocument.graphState, processor.document.colourPresets, graphDocument.undoManager),
      patchControls      (processor, processor.document.patchFiles),
      standalone         (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone),
      transportControls  (graphDocument.undoManager, processor.valueTreeState, standalone),
      titleBar           (nodeCanvas, nodeController, graphDocument, notePreviewGestures, patchControls, transportControls),
      bottomBar          (nodeCanvas, graphDocument, processor.document.colourPresets, processor.document.ornamentLibraries),
      playback           (processor.playback),
      graphPublishing    (processor.rtGraphBuilder)
{
    wireParts();

    addAndMakeVisible(port);
    addAndMakeVisible(canvasFrame);
    addAndMakeVisible(menuArea);
    addAndMakeVisible(titleBar);
    addAndMakeVisible(bottomBar);
}

void EditorWorkspace::layout()
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const int barRowHeight    = MenuArea::stripHeight + barCanvasGap;
    const int menuColumnWidth = menuArea.resizer.shownSize() + KitUI::Theme::windowGutter;

    const auto windowArea = getLocalBounds().reduced(KitUI::Theme::windowGutter);

    auto bounds = windowArea;

    const auto menuAreaBounds = bounds.removeFromLeft(menuColumnWidth).withTrimmedRight(KitUI::Theme::windowGutter);
    const auto titleArea      = bounds.removeFromTop(barRowHeight).withTrimmedBottom(barCanvasGap);
    const auto bottomArea     = bounds.removeFromBottom(barRowHeight).withTrimmedTop(barCanvasGap);

    canvasFrame.canvasArea = bounds;

    menuArea   .setBounds(menuAreaBounds);
    titleBar   .setBounds(titleArea);
    bottomBar  .setBounds(bottomArea);
    port       .setBounds(windowArea);
    canvasFrame.setBounds(getLocalBounds());

    lookAndFeel.frostedGlass.unfrostedArea = nodeCanvas.getLocalArea(this, bounds);
}

void EditorWorkspace::applyPlaybackState(bool shouldPlay)
{
    transportControls.playButton->setSelected(shouldPlay);

    nodeCanvas.playbackOverlay.setPlaybackActive(shouldPlay);

    graphPublishing.handleUpdateNowIfNeeded();
}

void EditorWorkspace::wireParts()
{
    titleBar.onDisplayModeChanged = [this](Node::DisplayMode mode) { bottomBar.applyDisplayMode(mode); };
    port.onTransformChanged       = [this](const juce::AffineTransform& transform, float zoom) { nodeCanvas.applyViewTransform(transform, zoom); };

    nodeCanvas.tools.onToolChanged = [this](CanvasTool tool) {
        const bool previewSelected = tool == CanvasTool::NotePreview;

        titleBar.quaverTool->setSelected(previewSelected);

        bottomBar.applyActiveTool(tool);
    };

    transportControls.onPlayRequested = [this]() {
        const bool shouldPlay = ! playback.standalonePlayRequested.load();

        playback.standalonePlayRequested.store(shouldPlay);

        applyPlaybackState(shouldPlay);
    };

    transportControls.onResetRequested = [this]() {
        playback.resetRequested.store(true);

        nodeCanvas.playbackOverlay.resetAllProgress();
    };
}
