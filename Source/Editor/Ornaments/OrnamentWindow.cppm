export module SequenceTree.Editor:OrnamentWindow;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

import :OrnamentBuildPanel;
import :OrnamentSelectionPanel;

/*
    OrnamentWindow lets the user manage the patch's ornament libraries and edit individual
    ornaments. OrnamentSelectionPanel chooses the ornament that OrnamentBuildPanel displays.

    While this window has focus, undo and redo apply to the ornament editing history. Graph
    editing shortcuts remain inactive.

    SequenceTreeAudioProcessorEditor owns the window and creates it when the user first opens it.
*/

export class OrnamentWindow : public juce::Component, public juce::ApplicationCommandTarget
{
public:

    OrnamentWindow(KitUI::CustomLookAndFeel& lookAndFeel, OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::ValueTree canvasSettings,
                   juce::UndoManager& undoManager, juce::ApplicationCommandManager& commandManager);
    ~OrnamentWindow() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info) override;

    bool keyPressed(const juce::KeyPress& key) override;
    bool perform   (const InvocationInfo& info) override;

    juce::Point<int> narrowestSize() const;

    juce::ApplicationCommandTarget* getNextCommandTarget() override;

    static constexpr juce::Point<float> openingScale { 1.0f, 2.0f };

    static constexpr int borderWidth = 1;

private:

    juce::UndoManager&               undoManager;
    juce::ApplicationCommandManager& commandManager;

    int selectionPanelWidth = 0;

    OrnamentSelectionPanel selectionPanel;
    OrnamentBuildPanel     buildPanel;
};
