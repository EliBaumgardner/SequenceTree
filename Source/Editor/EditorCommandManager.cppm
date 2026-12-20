export module SequenceTree.Editor:EditorCommandManager;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

/*
    EditorCommandManager routes keyboard shortcuts to the focused editor or component.
    EditorCommandManager::perform applies graph commands when the graph window has focus. The
    ornament window can handle its own undo and redo without changing the graph.

    For a paste, pastePositionOnCanvas chooses the pointer position over the canvas or the middle
    of the visible area when the pointer is elsewhere.
*/

export class Titlebar;
export class NodeCanvas;
class SelectionGestures;

export class EditorCommandManager : public juce::ApplicationCommandManager,
                             public juce::ApplicationCommandTarget
{
public:

    EditorCommandManager(SequenceTreeAudioProcessor& processor, Titlebar& titleBar, NodeCanvas& nodeCanvas, ArsNovaUI::DynamicPort& port, SelectionGestures& selectionGestures);

    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info) override;

    bool perform(const InvocationInfo& info) override;

    ApplicationCommandTarget* getFirstCommandTarget(juce::CommandID commandID) override;
    ApplicationCommandTarget* getNextCommandTarget () override;

private:
    juce::Point<int> pastePositionOnCanvas();

    SequenceTreeAudioProcessor& processor;
    Titlebar&                   titleBar;
    NodeCanvas&                 nodeCanvas;
    ArsNovaUI::DynamicPort&     port;
    SelectionGestures&          selectionGestures;

    static constexpr juce::CommandID togglePlaybackCommand    = 1;
    static constexpr juce::CommandID toggleNotePreviewCommand = 2;
};
