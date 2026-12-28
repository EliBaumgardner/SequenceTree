export module SequenceTree.Editor:TraversalRulesWindow;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :RuleTabBar;
import :RuleTreePanel;
import :RulesBottomPanel;

/*
    TraversalRulesWindow lets the user write and check the Luau rules that direct voices through
    the graph. The script being edited can differ from the one running. A background check updates
    the editor only if the open script and its text still match what the checker read. Text typed
    in a page is stored in the rules' undo history, one step for each run of typing that a pause
    ends, so an edit made outside the plugin never replaces typing that cannot be brought back.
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
    void showChangedSource(KitUI::FilePage& page, const juce::String& source);
    void compileViewedPage();
    void showCheckStarted ();
    void showCompilation  (const RuleText& rule, const ScriptCompileResult& result);
    void showCompileStatus(int ruleId, const ScriptCompileResult& result);
    void showCaretPosition();

    void goToLocation     (ErrorLogPane::Location location);

    void handleAsyncUpdate() override;

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;

    std::optional<int> playingRuleId() const;

    std::optional<std::size_t> outlineEntryAt(int line) const;

    bool removeStalePages(TraversalRuleState& state);

    struct ViewedRule
    {
        KitUI::FilePage* page = nullptr;

        ScriptOutline outline;

        std::optional<int> ruleId;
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

    JuceKit::LatestJob<RuleText, ScriptCompileResult> pageCheck;

    std::unordered_map<int, std::unique_ptr<KitUI::FilePage>> filePages;

    ViewedRule viewed;

    juce::uint32 lastTypedMs = 0;

    juce::Rectangle<int> editorArea;

    JuceKit::TreeWatcher rulesWatcher   { *this, traversalRuleState.rules };
    JuceKit::TreeWatcher foldersWatcher { *this, traversalRuleState.folders };
};
