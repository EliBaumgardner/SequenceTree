#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Editor/Ornaments/Builder/OrnamentBuildPanel.h"
#include "Editor/Ornaments/Library/OrnamentSelectionPanel.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

/*
    The window for editing the patch's ornaments: the build panel for the chosen ornament on the
    left with no bar of its own, and the list of the patch's libraries on the right, whose width
    is set by dragging its edge and which can be dragged shut until only the bar of tools beside
    its resizer shows. It opens with the list at its narrowest width. Undo and redo inside it act
    on the ornaments' own history, kept apart from the graph's; every other key command goes on to
    the editor, and Escape leaves the build panel's modes.

    It opens in a pop-up when the bottom bar's ornament button asks, and, having no parent, sets its
    own look-and-feel.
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
