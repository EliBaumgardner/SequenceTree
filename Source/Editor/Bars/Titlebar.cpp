#include "Editor/Canvas/NodeCanvas.h"
#include <ArsNovaUI/Theme/IconLibrary.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Processor/PluginProcessor.h"
#include "Core/Model/TraversalInfo.h"
#include "Editor/Canvas/GraphDocument.h"
#include <ArsNovaUI/Menus/ContextMenu.h>

#include "Titlebar.h"

Titlebar::Titlebar(SequenceTreeAudioProcessor& processor, NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures)
    : ArsNovaUI::Bar     (nodeCanvas, Orientation::Horizontal, 0.0f),
      patchControls      (processor, processor.document.patch, processor.document.patchFolder),
      processor          (processor),
      nodeCanvas         (nodeCanvas),
      nodeController     (nodeController),
      graphDocument      (graphDocument),
      notePreviewGestures(notePreviewGestures),
      undoManager        (processor.document.undoManager),
      displaySelector    (undoManager),
      countField         (undoManager),
      tempoField         (undoManager)
{
    transportPane.look   = ArsNovaUI::ButtonPane::Look::Flat;
    buttonPane.look      = ArsNovaUI::ButtonPane::Look::Flat;
    undoRedoPane.look    = ArsNovaUI::ButtonPane::Look::Flat;
    quaverPane.look      = ArsNovaUI::ButtonPane::Look::Flat;
    displaySelector.look = ArsNovaUI::ItemSelector::Look::Flat;

    addAndMakeVisible(transportPane);
    addAndMakeVisible(quaverPane);
    addAndMakeVisible(buttonPane);
    addAndMakeVisible(displaySelector);
    addAndMakeVisible(undoRedoPane);
    addAndMakeVisible(patchControls);

    configureTransportPane();
    configureModePane();
    configureUndoRedoPane();
    configureQuaverPane();

    configureDisplaySelector();

    configureTempoField();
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
    playButton->setSelected(shouldPlay);

    processor.playback.isPlaying.store(shouldPlay);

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
    const int transportWidth  = transportPane.idealWidth(height);
    const int quaverWidth     = quaverPane.idealWidth(height);
    const int patchWidth      = patchControls.idealWidth(height);
    const int undoRedoWidth   = undoRedoPane.idealWidth(height);
    const int patchInset      = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int undoRedoInset   = juce::roundToInt(height * undoRedoPane.insetRatio);
    const int saveToUndoSpace = -(patchInset + undoRedoInset);

    const ArsNovaUI::Bar::Group transportGroup { { &transportPane, transportWidth }, { &quaverPane, quaverWidth, unrelatedItemSpace } };
    const ArsNovaUI::Bar::Group patchGroup     { { &patchControls, patchWidth, saveToUndoSpace }, { &undoRedoPane, undoRedoWidth } };
    const ArsNovaUI::Bar::Group createGroup    { { &buttonPane, buttonPane.idealWidth(height) } };
    const ArsNovaUI::Bar::Group viewGroup      { { &displaySelector, displaySelectorWidth } };

    return { { transportGroup, patchGroup }, { createGroup, viewGroup } };
}

void Titlebar::configureTransportPane()
{
    playButton = &transportPane.addButton(ArsNovaUI::IconLibrary::get().play, "Play / Pause",
                                          [this]() { applyPlaybackState(!processor.playback.isPlaying.load()); });

    playButton->state.look   = ArsNovaUI::ButtonState::Look::Raised;
    playButton->onRightClick = [this]() { showTransportMenu(); };

    if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone) {
        playButton->onClick = nullptr;

        playButton->setTooltip("Follows host transport");
    }

    playButton->setSelected(processor.playback.isPlaying.load());

    transportPane.addButton(ArsNovaUI::IconLibrary::get().skipBack, "Reset",
        [this]() { resetTraversals(); });

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone) {
        return;
    }

    syncButton = &transportPane.addButton(ArsNovaUI::IconLibrary::get().link, "Sync to host playhead",
        [this]() {
            const float syncValue = static_cast<float>(! syncButton->state.isSelected);

            syncAttachment->setValueAsCompleteGesture(syncValue);
        });

    syncAttachment = std::make_unique<juce::ParameterAttachment>(
        *processor.valueTreeState.getParameter(SequenceTreeAudioProcessor::hostSyncParameterId),
        [this](float synced) { syncButton->setSelected(synced >= 0.5f); });

    syncAttachment->sendInitialUpdate();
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
        [this]() {
            if (nodeCanvas.activeTool == NodeCanvas::CanvasTool::NotePreview) {
                nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);

                return;
            }

            nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::NotePreview);
        });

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
    auto addDisplayMode = [this](int itemId, juce::String label, NodeInfo::DisplayMode mode) {
        displaySelector.addItem(itemId, std::move(label), [this, mode]() {
            nodeCanvas.setDisplayMode(mode);

            if (onDisplayModeChanged) {
                onDisplayModeChanged(mode);
            }
        });
    };

    displaySelector.labelEditor.autoFitText = false;
    displaySelector.leadingIcon             = &ArsNovaUI::IconLibrary::get().eye;

    addDisplayMode(1, "pitch",       NodeInfo::DisplayMode::Pitch);
    addDisplayMode(2, "velocity",    NodeInfo::DisplayMode::Velocity);
    addDisplayMode(3, "countLimit",  NodeInfo::DisplayMode::CountLimit);
    addDisplayMode(4, "channel",     NodeInfo::DisplayMode::Channel);
    addDisplayMode(5, "repeatValue", NodeInfo::DisplayMode::RepeatValue);
    addDisplayMode(6, "probability", NodeInfo::DisplayMode::Probability);

    displaySelector.setSelectedItem(1);
}

void Titlebar::configureTempoField()
{
    auto tempoFormat = std::make_unique<ArsNovaUI::NumberFormat>(TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier,
                                                                 ArsNovaUI::ValueFormat::editableDecimalPlaces);

    tempoFormat->suffix = "x";

    tempoField.label.setText("tempo", juce::dontSendNotification);

    tempoField.editor.setFormat(std::move(tempoFormat));
    tempoField.editor.setTooltip("Tempo multiplier");

    tempoAttachment = std::make_unique<juce::ParameterAttachment>(
        *processor.valueTreeState.getParameter(SequenceTreeAudioProcessor::tempoParameterId),
        [this](float tempoMultiplier) { tempoField.editor.boundValue.setValue(tempoMultiplier); });

    tempoField.editor.onValueChange = [this]() {
        const double typedTempo = tempoField.editor.boundValue.getValue();

        const float tempoValue = static_cast<float>(typedTempo);

        tempoAttachment->setValueAsCompleteGesture(tempoValue);
    };

    tempoAttachment->sendInitialUpdate();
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

void Titlebar::showTransportMenu()
{
    ArsNovaUI::ContextMenu menu;

    menu.addComponent(tempoField, ArsNovaUI::Theme::menuContentWidth, ArsNovaUI::Theme::popupMenuItemHeight);

    menu.show(*playButton);
}

void Titlebar::changeListenerCallback(juce::ChangeBroadcaster*)
{
    undoButton->setEnabled(undoManager.canUndo());
    redoButton->setEnabled(undoManager.canRedo());
}
