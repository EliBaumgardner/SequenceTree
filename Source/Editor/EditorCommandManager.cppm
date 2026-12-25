export module SequenceTree.Editor:EditorCommandManager;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;

/*
    EditorCommandManager routes keyboard commands to the window with focus. A command that the
    ornament editor leaves unhandled must stay in that window. Otherwise pressing Delete while
    drawing a symbol could remove selected nodes in the graph behind it.
*/

export class EditorWorkspace;

export class EditorCommandManager : public juce::ApplicationCommandManager,
                             public juce::ApplicationCommandTarget
{
public:

    EditorCommandManager(SequenceTreeAudioProcessor& processor, EditorWorkspace& workspace);

    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info) override;

    bool perform(const InvocationInfo& info) override;

    ApplicationCommandTarget* getFirstCommandTarget(juce::CommandID commandID) override;
    ApplicationCommandTarget* getNextCommandTarget () override;

private:

    bool performGraphEdit(juce::CommandID commandID);

    juce::Point<int> pastePositionOnCanvas();

    SequenceTreeAudioProcessor& processor;
    EditorWorkspace&            workspace;

    static constexpr juce::CommandID togglePlaybackCommand    = 1;
    static constexpr juce::CommandID toggleNotePreviewCommand = 2;
};
