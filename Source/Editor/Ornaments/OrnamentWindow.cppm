export module SequenceTree.Editor:OrnamentWindow;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;

import :OrnamentBuildPanel;
import :OrnamentSelectionPanel;

/*
    OrnamentWindow brings the patch's ornament library and the phrase and symbol editors into one
    window. It routes undo and redo to the patch's separate ornament history, so undoing a pen
    stroke leaves the main graph untouched.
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

    juce::Point<int> narrowestSize();

    juce::ApplicationCommandTarget* getNextCommandTarget() override;

    static constexpr juce::Point<float> openingScale { 1.0f, 2.0f };

    static constexpr int borderWidth = 1;

private:

    juce::UndoManager&               undoManager;
    juce::ApplicationCommandManager& commandManager;

    OrnamentSelectionPanel selectionPanel;
    OrnamentBuildPanel     buildPanel;
};
