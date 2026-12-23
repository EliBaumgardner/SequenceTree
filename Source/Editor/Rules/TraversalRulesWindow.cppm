export module SequenceTree.Editor:TraversalRulesWindow;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :RulePageCompiler;
import :RuleTabBar;
import :RuleTreePanel;
import :RulesBottomPanel;

/*
    TraversalRulesWindow lets the user write and test the Luau rules that choose a path through
    the graph. A tab can show a different rule from the one selected for playback.

    RulePageCompiler checks the text on screen as the user types, and the window shows the result
    only while the page and text still match. ActiveRulePublisher independently compiles the rule
    selected for playback, even with the window closed.

    The tab and the row marked as live belong to the rule whose script is playing
    (Snapshot::scriptRuleId). When the user makes a rule live that does not compile, the mark stays
    where it is and the window opens that rule to show its errors.

    SequenceTreeAudioProcessorEditor owns the window and creates it when the user first opens it.
*/

export class TraversalRulesWindow : public juce::Component,
                             private juce::ValueTree::Listener,
                             private juce::AsyncUpdater
{
public:

    TraversalRulesWindow(KitUI::CustomLookAndFeel& lookAndFeel, PluginDocument& document, ActiveRulePublisher& activeRule, AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, KitUI::TerminalSession& terminalSession);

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

    static constexpr float resizerWidthRatio = 0.167f;

private:

    void configureWindowComponents(KitUI::CustomLookAndFeel& lookAndFeel);

    void addRule     (int folderId);
    void removeRule  (int ruleId);
    void removeFolder(int folderId);
    void makeRuleLive(int ruleId);

    void syncWithRuleState();
    void showPlayingRule  ();
    void refreshTabs      ();
    void syncRulePages    (TraversalRuleState& state);

    void viewRule(int ruleId);
    void closeTab(int ruleId);

    void createPage       (int ruleId, const juce::String& source);
    void compileViewedPage();
    void showCheckStarted ();
    void showCompilation  (const RuleCompiler::Compilation& completed);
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
    int playingRuleId  () const;
    std::optional<std::size_t> outlineEntryAt(int line) const;

    bool removeStalePages(TraversalRuleState& state);

    struct ViewedRule
    {
        KitUI::FilePage* page = nullptr;

        ScriptOutline outline;

        int ruleId = -1;
    };

    KitUI::PanelResizer resizer;
    juce::Component     sidePanel;

    KitUI::CaptionLabel panelTitle;

    RuleTreePanel    treePanel;
    RulesBottomPanel bottomPanel;

    RuleTabBar  tabBar;
    KitUI::PathBar pathBar;

    TraversalRuleState&  traversalRuleState;
    juce::UndoManager&   undoManager;
    ActiveRulePublisher& activeRule;

    RulePageCompiler pageCompiler;

    std::unordered_map<int, std::unique_ptr<KitUI::FilePage>> filePages;

    ViewedRule viewed;

    juce::Rectangle<int> editorArea;

    int panelWidth = defaultPanelWidth;
};
