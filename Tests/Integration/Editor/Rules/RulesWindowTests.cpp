import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("the rules window shows a rule's source when it is changed from outside the window", "[editor][rules]")
{
    KitUI::CustomLookAndFeel lookAndFeel;
    KitUI::TerminalSession       terminalSession;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->activeRule, processor->bridge, processor->playback.isPlaying, terminalSession);

    const juce::String changedSource = "class Walk { main() { advance(); } }";

    const int ruleId = ruleState.activeRuleId;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);
    window.openRule(ruleId);

    ruleState.setRuleSource(ruleId, changedSource, JuceKit::Edit::untracked);

    KitUI::FilePage* const shownPage = KitUI::findComponent<KitUI::FilePage>(window);

    REQUIRE(shownPage != nullptr);

    CHECK(shownPage->getDocument().getAllContent() == changedSource);
}

TEST_CASE("text typed in a rule page before and after an edit made outside is each an undo step of its own", "[editor][rules]")
{
    KitUI::CustomLookAndFeel lookAndFeel;
    KitUI::TerminalSession   terminalSession;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    PluginDocument&     document  = processor->document;
    TraversalRuleState& ruleState = document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, document, processor->activeRule, processor->bridge, processor->playback.isPlaying, terminalSession);

    const juce::String typedSource   = "local Walk = {} function Walk.main(self) advance(2) end return Walk";
    const juce::String outsideSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";
    const juce::String retypedSource = "local Walk = {} function Walk.main(self) advance(4) end return Walk";

    const int          ruleId         = ruleState.activeRuleId;
    const juce::String startingSource = ruleState.activeRuleSource();

    const int stepCount = 3;

    juce::StringArray undone;
    juce::StringArray redone;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);
    window.openRule(ruleId);

    document.workspaceSync.open();

    KitUI::FilePage* const shownPage = KitUI::findComponent<KitUI::FilePage>(window);

    const juce::File ruleFile = document.workspaceSync.directory.getChildFile(document.workspaceSync.relativePathOf(ruleId));

    REQUIRE(shownPage != nullptr);

    shownPage->selectAll();
    shownPage->insertTextAtCaret(typedSource);

    REQUIRE(ruleFile.replaceWithText(outsideSource));

    document.workspaceSync.readRules();

    REQUIRE(ruleState.activeRuleSource() == outsideSource);

    shownPage->selectAll();
    shownPage->insertTextAtCaret(retypedSource);

    for (int step = 0; step < stepCount; ++step) {
        document.ruleUndoManager.undo();

        undone.add(ruleState.activeRuleSource());
    }

    for (int step = 0; step < stepCount; ++step) {
        document.ruleUndoManager.redo();

        redone.add(ruleState.activeRuleSource());
    }

    CHECK(undone == juce::StringArray { outsideSource, typedSource, startingSource });
    CHECK(redone == juce::StringArray { typedSource, outsideSource, retypedSource });
    CHECK(shownPage->getDocument().getAllContent() == retypedSource);
    CHECK_FALSE(document.undoManager.canUndo());
}

TEST_CASE("the rules window lists a rule's compile errors in its drawer, and an error's row takes the caret to it", "[editor][rules]")
{
    KitUI::CustomLookAndFeel lookAndFeel;
    KitUI::TerminalSession       terminalSession;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->activeRule, processor->bridge, processor->playback.isPlaying, terminalSession);

    const juce::String brokenSource = "local Walk = {}\nfunction Walk.main(self)\n    local pitch = = 3\nend\nreturn Walk\n";

    const int ruleId = ruleState.activeRuleId;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    ruleState.setRuleSource(ruleId, brokenSource, JuceKit::Edit::untracked);

    window.openRule(ruleId);

    RulesBottomPanel* const bottomPanel = KitUI::findComponent<RulesBottomPanel>(window);
    KitUI::FilePage* const  shownPage   = KitUI::findComponent<KitUI::FilePage>(window);

    REQUIRE(bottomPanel != nullptr);
    REQUIRE(shownPage != nullptr);

    CHECK(bottomPanel->errorLogPane.locations.empty());

    REQUIRE(JuceKit::MessageLoop::pumpUntil([bottomPanel] { return ! bottomPanel->errorLogPane.locations.empty(); }));

    const ErrorLogPane::Location firstError = bottomPanel->errorLogPane.locations.front();

    const int errorTotal = static_cast<int>(bottomPanel->errorLogPane.locations.size());

    CHECK(bottomPanel->drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == errorTotal);
    CHECK(bottomPanel->drawer.statusTone == KitUI::BottomDrawer::StatusTone::Error);
    CHECK(bottomPanel->getBottom() == window.getHeight());

    REQUIRE(bottomPanel->errorLogPane.onNavigateToLocation != nullptr);

    bottomPanel->errorLogPane.onNavigateToLocation(firstError);

    const juce::CodeDocument::Position caret = shownPage->getCaretPos();

    CHECK(caret.getLineNumber() == firstError.line - 1);
    CHECK(caret.getIndexInLine() == firstError.column - 1);
}

TEST_CASE("the rules window reports a rule that fails when it first runs instead of calling it compiled", "[editor][rules]")
{
    KitUI::CustomLookAndFeel lookAndFeel;
    KitUI::TerminalSession       terminalSession;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->activeRule, processor->bridge, processor->playback.isPlaying, terminalSession);

    const juce::String tablelessSource = "local Walk = {}\nfunction Walk.main(self)\nend\n";

    const int ruleId = ruleState.activeRuleId;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    const int otherRule = ruleState.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    window.openRule(otherRule);

    ruleState.setRuleSource(ruleId, tablelessSource, JuceKit::Edit::untracked);

    window.openRule(ruleId);

    RulesBottomPanel* const bottomPanel = KitUI::findComponent<RulesBottomPanel>(window);

    REQUIRE(bottomPanel != nullptr);

    CHECK(JuceKit::MessageLoop::pumpUntil([bottomPanel] { return bottomPanel->drawer.statusText == "1 error"; }));
}
