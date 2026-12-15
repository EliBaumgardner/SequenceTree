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
    The bar along the top of the editor, for playback, editing and what new nodes are: play and
    reset (and, in a plugin host, host sync) beside the note preview tool, the patch controls with
    undo and redo, three buttons that choose whether a drag creates a node, a modulator or a
    traversal flag, and a selector for which value nodes display. Play starts the roots' traversals
    and the arrows' progress, and makes sure the audio thread has the traversals before the next
    block; in a plugin host it follows the host's transport instead. Right-clicking the play button
    sets the tempo multiplier, and right-clicking the note preview tool sets how many notes a
    preview plays and whether it repeats.

    It is drawn as frosted glass over the canvas. EditorWorkspace owns it.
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
