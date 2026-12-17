module;

#include <atomic>
#include <cstddef>
#include <memory>
#include <unordered_map>

export module SequenceTree.Editor:TraversalRulesWindow;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :RuleTabBar;
import :RuleTreePanel;
import :RulesBottomPanel;

/*
    TraversalRulesWindow lets the user write and test the Luau rules that choose a path through
    the graph. A tab can show a different rule from the one selected for playback.

    TraversalRulesWindow::compileViewedPage requests a check of the current text. The editor uses
    the result only while the page and text still match. AudioSnapshotPublisher independently
    compiles the rule selected for playback, even with the window closed.
*/

export class TraversalRulesWindow : public juce::Component,
                             private juce::Timer,
                             private juce::ValueTree::Listener,
                             private juce::AsyncUpdater
{
public:

    TraversalRulesWindow(ArsNovaUI::CustomLookAndFeel& lookAndFeel, PluginDocument& document, AudioSnapshotPublisher& snapshots, AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, ArsNovaUI::TerminalSession& terminalSession);

    ~TraversalRulesWindow() override;

    void paint            (juce::Graphics& graphics) override;
    void paintOverChildren(juce::Graphics& graphics) override;
    void resized () override;

    void openRule(int ruleId);

    static constexpr int defaultWidth      = 600;
    static constexpr int defaultHeight     = 360;
    static constexpr int minContentWidth   = 200;
    static constexpr int minPanelWidth     = 96;
    static constexpr int defaultPanelWidth = 190;
    static constexpr int compileDelayMs    = 250;

    static constexpr float resizerWidthRatio = 0.167f;

private:

    void configureWindowComponents(ArsNovaUI::CustomLookAndFeel& lookAndFeel);

    void addRule     (int folderId);
    void removeRule  (int ruleId);
    void removeFolder(int folderId);
    void makeRuleLive(int ruleId);

    void syncWithRuleState();
    void refreshTabs      ();
    void syncRulePages    (TraversalRuleState& state);

    void viewRule(int ruleId);
    void closeTab(int ruleId);

    void createPage       (int ruleId, const juce::String& source);
    void compileViewedPage();
    void timerCallback    () override;
    void showCompileStatus(const ScriptCompileResult& result);
    void showCaretPosition();
    void setPanelWidth    (int newWidth);
    void goToLocation     (ErrorLogPane::Location location);

    void handleAsyncUpdate() override;

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;

    int clampPanelWidth(int newWidth) const;
    int outlineEntryAt (int line) const;

    bool removeStalePages(TraversalRuleState& state);

    struct ViewedRule
    {
        ArsNovaUI::FilePage* page = nullptr;

        ScriptOutline outline;

        std::shared_ptr<AudioSnapshotPublisher::Compilation> compilation;

        int ruleId = -1;
    };

    ArsNovaUI::PanelResizer resizer;
    juce::Component         sidePanel;

    ArsNovaUI::CaptionLabel panelTitle;

    RuleTreePanel    treePanel;
    RulesBottomPanel bottomPanel;

    RuleTabBar  tabBar;
    ArsNovaUI::PathBar pathBar;

    TraversalRuleState&     traversalRuleState;
    juce::UndoManager&      undoManager;
    AudioSnapshotPublisher& snapshots;

    std::unordered_map<int, std::unique_ptr<ArsNovaUI::FilePage>> filePages;

    ViewedRule viewed;

    juce::Rectangle<int> editorArea;

    int panelWidth = defaultPanelWidth;
};
