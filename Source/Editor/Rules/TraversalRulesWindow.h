#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/PanelResizer.h>

#include <ArsNovaUI/Editors/FilePage.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include <ArsNovaUI/Bars/PathBar.h>
#include "RuleTabBar.h"
#include "RuleTreePanel.h"
#include "Core/Script/ScriptCompiler.h"

/*
    The window for writing traversal rule scripts, laid out like a code editor: the rules in their
    folders down the side, open rules as tabs, a path bar showing where the caret is, and the editor
    with a status bar. Adding, renaming, moving and deleting rules and folders are undo steps on the
    document, while each page keeps its own undo history for typing. Shortly after typing stops, the
    text is compiled to mark errors and show the instruction count.

    The window never sends a rule to playback; AudioSnapshotPublisher does that on its own, so
    playback follows the rules whether or not the window is open. The window follows changes made
    elsewhere, such as a loaded patch. PluginEditor opens it from the terminal icon, and, having no
    parent, it sets its own look-and-feel.
*/

class TraversalRuleState;

class TraversalRulesWindow : public juce::Component,
                             private juce::Timer,
                             private juce::ValueTree::Listener,
                             private juce::AsyncUpdater
{
public:

    TraversalRulesWindow(ArsNovaUI::CustomLookAndFeel& lookAndFeel, TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager);

    ~TraversalRulesWindow() override;

    void paint            (juce::Graphics& graphics) override;
    void paintOverChildren(juce::Graphics& graphics) override;
    void resized () override;

    void openRule(int ruleId);

    static constexpr int defaultWidth      = 600;
    static constexpr int defaultHeight     = 360;
    static constexpr int minContentWidth   = 200;
    static constexpr int statusBarHeight   = 18;
    static constexpr int minPanelWidth     = 96;
    static constexpr int defaultPanelWidth = 190;
    static constexpr int compileDelayMs    = 250;

    static constexpr float resizerWidthRatio = 0.167f;

private:

    void addRule     (int folderId);
    void removeRule  (int ruleId);
    void removeFolder(int folderId);
    void makeRuleLive(int ruleId);
    void syncWithRuleState ();
    void refreshTabs ();

    void viewRule(int ruleId);
    void closeTab(int ruleId);

    void createPage   (int ruleId, const juce::String& source);
    void compileViewedPage ();
    void showCaretPosition ();
    void setStatus    (const juce::String& text, bool isError);
    void setPanelWidth(int newWidth);

    void timerCallback    () override;
    void handleAsyncUpdate() override;

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;

    int clampPanelWidth(int newWidth) const;
    int outlineEntryAt (int line) const;

    struct ViewedRule
    {
        ArsNovaUI::FilePage* page = nullptr;

        ScriptOutline outline;

        int ruleId = -1;
    };

    ArsNovaUI::PanelResizer resizer;
    juce::Component         sidePanel;

    ArsNovaUI::CaptionLabel panelTitle;

    RuleTreePanel treePanel;

    RuleTabBar  tabBar;
    ArsNovaUI::PathBar pathBar;

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    std::unordered_map<int, std::unique_ptr<ArsNovaUI::FilePage>> filePages;

    ViewedRule viewed;

    juce::Rectangle<int> editorArea;

    juce::String statusText;
    juce::String caretText;

    int panelWidth = defaultPanelWidth;

    bool statusIsError = false;
};
