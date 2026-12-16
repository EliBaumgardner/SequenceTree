#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Editor/Ornaments/Builder/OrnamentBuildPanel.h"
#include "Editor/Ornaments/Library/OrnamentSelectionPanel.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

/*
    OrnamentWindow lets the user manage the patch's ornament libraries and edit individual
    ornaments. OrnamentSelectionPanel chooses the ornament that OrnamentBuildPanel displays.

    While this window has focus, undo and redo apply to the ornament editing history. Graph
    editing shortcuts remain inactive.
*/

class OrnamentLibraries;
class PublishedLibraries;

class OrnamentWindow : public juce::Component, public juce::ApplicationCommandTarget
{
public:

    OrnamentWindow(ArsNovaUI::CustomLookAndFeel& lookAndFeel, OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::ValueTree canvasSettings,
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
