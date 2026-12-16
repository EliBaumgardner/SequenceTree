#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Menus/ItemSelector.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "PatchControls.h"
#include <ArsNovaUI/Menus/MenuFieldRow.h>
#include "Editor/Canvas/Gestures/NodeController.h"
#include "Editor/Nodes/Node.h"

/*
    Titlebar connects the controls above the graph to playback and editing. The user can start or
    reset playback, choose what a drag creates and select the value shown on each node.

    Titlebar::applyPlaybackState keeps the transport controls in step with playback. The note
    preview controls configure NotePreviewGestures so the user can listen from a chosen node.
*/

class NodeCanvas;
class GraphDocument;
class SequenceTreeAudioProcessor;

class Titlebar : public ArsNovaUI::Bar, private juce::ChangeListener
{
public:

    Titlebar(SequenceTreeAudioProcessor& processor, NodeCanvas& nodeCanvas, NodeController& nodeController, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures);
    ~Titlebar() override;

    void resized() override;

    void applyPlaybackState(bool shouldPlay);

    int narrowestWidth();

    std::function<void(Node::DisplayMode)> onDisplayModeChanged;

    PatchControls patchControls;

    ArsNovaUI::IconButton* quaverTool = nullptr;

private:

    ArsNovaUI::Bar::Layout makeLayout();

    void configureTransportPane  ();
    void configureModePane       ();
    void configureUndoRedoPane   ();
    void configureQuaverPane     ();
    void configureDisplaySelector();
    void configureTempoField     ();

    void resetTraversals   ();
    void showQuaverMenu    ();
    void showTransportMenu ();

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    static constexpr int displaySelectorWidth = 70;

    SequenceTreeAudioProcessor& processor;
    NodeCanvas&                 nodeCanvas;
    NodeController&             nodeController;
    GraphDocument&              graphDocument;
    NotePreviewGestures&        notePreviewGestures;
    juce::UndoManager&          undoManager;

    ArsNovaUI::ButtonPane transportPane;
    ArsNovaUI::ButtonPane buttonPane;
    ArsNovaUI::ButtonPane undoRedoPane;
    ArsNovaUI::ButtonPane quaverPane;

    ArsNovaUI::ItemSelector displaySelector;

    ArsNovaUI::MenuFieldRow countField;
    ArsNovaUI::MenuFieldRow tempoField;

    ArsNovaUI::IconButton* playButton = nullptr;
    ArsNovaUI::IconButton* syncButton = nullptr;

    ArsNovaUI::IconButton* undoButton = nullptr;
    ArsNovaUI::IconButton* redoButton = nullptr;

    std::unique_ptr<juce::ParameterAttachment> tempoAttachment;
    std::unique_ptr<juce::ParameterAttachment> syncAttachment;
};
