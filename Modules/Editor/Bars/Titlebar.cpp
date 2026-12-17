module;

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

Titlebar::Titlebar(SequenceTreeAudioProcessor& processor, NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures)
    : ArsNovaUI::Bar     (nodeCanvas, Orientation::Horizontal, 0.0f),
      patchControls      (processor, processor.document.patch, processor.document.patchFolder),
      processor          (processor),
      nodeCanvas         (nodeCanvas),
      nodeController     (nodeController),
      graphDocument      (graphDocument),
      notePreviewGestures(notePreviewGestures),
      undoManager        (processor.document.undoManager),
      transportControls  (undoManager, processor.valueTreeState, processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone),
      displaySelector    (undoManager),
      countField         (undoManager)
{
    buttonPane.look      = ArsNovaUI::ButtonPane::Look::Flat;
    undoRedoPane.look    = ArsNovaUI::ButtonPane::Look::Flat;
    quaverPane.look      = ArsNovaUI::ButtonPane::Look::Flat;
    displaySelector.look = ArsNovaUI::ItemSelector::Look::Flat;

    addAndMakeVisible(transportControls);
    addAndMakeVisible(quaverPane);
    addAndMakeVisible(buttonPane);
    addAndMakeVisible(displaySelector);
    addAndMakeVisible(undoRedoPane);
    addAndMakeVisible(patchControls);

    transportControls.onPlayRequested = [this]() {
        const bool shouldPlay = !this->processor.playback.standalonePlayRequested.load();

        this->processor.playback.standalonePlayRequested.store(shouldPlay);

        applyPlaybackState(shouldPlay);
    };

    transportControls.onResetRequested = [this]() { resetTraversals(); };

    transportControls.playButton->setSelected(processor.playback.isPlaying.load());

    configureModePane();
    configureUndoRedoPane();
    configureQuaverPane();
    configureDisplaySelector();
}

Titlebar::~Titlebar()
{
    undoManager.removeChangeListener(this);
}

void Titlebar::resized()
{
    const float textHeight = ArsNovaUI::Theme::textHeight;

    const ArsNovaUI::Bar::Layout layout = makeLayout();

    displaySelector.labelEditor.setFontHeight(textHeight);

    placeLayout(layout);
}

void Titlebar::applyPlaybackState(bool shouldPlay)
{
    transportControls.playButton->setSelected(shouldPlay);

    nodeCanvas.setPlaybackActive(shouldPlay);

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();
}

int Titlebar::narrowestWidth()
{
    const ArsNovaUI::Bar::Layout layout = makeLayout();

    return layoutWidth(layout);
}

ArsNovaUI::Bar::Layout Titlebar::makeLayout()
{
    const int height          = getContentBounds().getHeight();
    const int transportWidth  = transportControls.idealWidth(height);
    const int quaverWidth     = quaverPane.idealWidth(height);
    const int patchWidth      = patchControls.idealWidth(height);
    const int undoRedoWidth   = undoRedoPane.idealWidth(height);
    const int patchInset      = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int undoRedoInset   = juce::roundToInt(height * undoRedoPane.insetRatio);
    const int saveToUndoSpace = -(patchInset + undoRedoInset);

    const ArsNovaUI::Bar::Group transportGroup { { &transportControls, transportWidth }, { &quaverPane, quaverWidth, unrelatedItemSpace } };
    const ArsNovaUI::Bar::Group patchGroup     { { &patchControls, patchWidth, saveToUndoSpace }, { &undoRedoPane, undoRedoWidth } };
    const ArsNovaUI::Bar::Group createGroup    { { &buttonPane, buttonPane.idealWidth(height) } };
    const ArsNovaUI::Bar::Group viewGroup      { { &displaySelector, displaySelectorWidth } };

    return { { transportGroup, patchGroup }, { createGroup, viewGroup } };
}

void Titlebar::configureModePane()
{
    buttonPane.selection = ArsNovaUI::ButtonPane::Selection::ExclusiveOrNone;

    buttonPane.onSelectionChanged = [this](const ArsNovaUI::IconButton* selected) {
        nodeController.arrowGestures.setArrowMode(selected == nullptr);
    };

    ArsNovaUI::IconButton& nodeButton = buttonPane.addButton(ArsNovaUI::IconLibrary::get().circle, "Node",
        [this]() { graphDocument.creationMode = NodeCreationMode::Node; });

    ArsNovaUI::IconButton& modulatorButton = buttonPane.addButton(ArsNovaUI::IconLibrary::get().roundedSquare, "Modulator",
        [this]() { graphDocument.creationMode = NodeCreationMode::Modulator; });

    ArsNovaUI::IconButton& flagButton = buttonPane.addButton(ArsNovaUI::IconLibrary::get().triangle, "Flag",
        [this]() { graphDocument.creationMode = NodeCreationMode::TraversalFlag; });

    nodeButton.state.look      = ArsNovaUI::ButtonState::Look::Raised;
    modulatorButton.state.look = ArsNovaUI::ButtonState::Look::Raised;
    flagButton.state.look      = ArsNovaUI::ButtonState::Look::Raised;

    buttonPane.setSelectedButton(&nodeButton);
}

void Titlebar::configureUndoRedoPane()
{
    undoButton = &undoRedoPane.addButton(ArsNovaUI::IconLibrary::get().undo, "Undo",
        [this]() { undoManager.undo(); });

    redoButton = &undoRedoPane.addButton(ArsNovaUI::IconLibrary::get().redo, "Redo",
        [this]() { undoManager.redo(); });

    undoManager.addChangeListener(this);

    changeListenerCallback(&undoManager);
}

void Titlebar::configureQuaverPane()
{
    auto countFormat = std::make_unique<ArsNovaUI::NumberFormat>(NodeInfo::minimumCountLimit, NodeInfo::maximumCountLimit);

    quaverTool = &quaverPane.addButton(ArsNovaUI::IconLibrary::get().quaver, "Note",
        [this]() { nodeCanvas.toggleTool(NodeCanvas::CanvasTool::NotePreview); });

    quaverTool->state.look   = ArsNovaUI::ButtonState::Look::Raised;
    quaverTool->onRightClick = [this]() { showQuaverMenu(); };

    countFormat->suffix = "x";

    countField.label.setText("count", juce::dontSendNotification);

    countField.editor.setFormat(std::move(countFormat));
    countField.editor.setTooltip("Preview count");

    countField.editor.boundValue.referTo(notePreviewGestures.count);
}

void Titlebar::configureDisplaySelector()
{
    auto addDisplayMode = [this](int itemId, juce::String label, Node::DisplayMode mode) {
        displaySelector.addItem(itemId, std::move(label), [this, mode]() {
            nodeCanvas.setDisplayMode(mode);

            if (onDisplayModeChanged) {
                onDisplayModeChanged(mode);
            }
        });
    };

    displaySelector.labelEditor.autoFitText = false;
    displaySelector.leadingIcon             = &ArsNovaUI::IconLibrary::get().eye;

    addDisplayMode(1, "pitch",       Node::DisplayMode::Pitch);
    addDisplayMode(2, "velocity",    Node::DisplayMode::Velocity);
    addDisplayMode(3, "countLimit",  Node::DisplayMode::CountLimit);
    addDisplayMode(4, "channel",     Node::DisplayMode::Channel);
    addDisplayMode(5, "repeatValue", Node::DisplayMode::RepeatValue);
    addDisplayMode(6, "probability", Node::DisplayMode::Probability);

    displaySelector.setSelectedItem(1);
}

void Titlebar::resetTraversals()
{
    processor.playback.resetRequested.store(true);

    nodeCanvas.resetAllProgress();
}

void Titlebar::showQuaverMenu()
{
    ArsNovaUI::ContextMenu menu;

    menu.addItem("repeat", ArsNovaUI::ContextMenu::ItemKind::Toggle, [this]() { notePreviewGestures.toggleRepeat(); }, true, notePreviewGestures.repeat);
    menu.addSeparator();
    menu.addComponent(countField, ArsNovaUI::Theme::menuContentWidth, ArsNovaUI::Theme::popupMenuItemHeight);
    menu.show(*quaverTool);
}

void Titlebar::changeListenerCallback(juce::ChangeBroadcaster*)
{
    undoButton->setEnabled(undoManager.canUndo());
    redoButton->setEnabled(undoManager.canRedo());
}
