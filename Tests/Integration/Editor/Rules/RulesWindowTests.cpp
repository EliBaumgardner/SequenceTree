#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Editors/FilePage.h>
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Editor/Rules/BottomPanel/RulesBottomPanel.h"
#include "Processor/Document/Rules/TraversalRuleState.h"
#include "Processor/PluginProcessor.h"
#include "Support/ProcessorHarness.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

TEST_CASE("the rules window shows a rule's source when it is changed from outside the window", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->snapshots, processor->bridge, processor->playback.isPlaying, processor->projectTerminal);

    const juce::String changedSource = "class Walk { main() { advance(); } }";

    const int ruleId = ruleState.activeRuleId;

    ArsNovaUI::FilePage* shownPage = nullptr;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);
    window.openRule(ruleId);

    ruleState.setRuleSource(ruleId, changedSource, nullptr);

    for (juce::Component* child : window.getChildren()) {
        if (auto* page = dynamic_cast<ArsNovaUI::FilePage*>(child)) {
            shownPage = page;
        }
    }

    REQUIRE(shownPage != nullptr);

    CHECK(shownPage->getDocument().getAllContent() == changedSource);
}

TEST_CASE("the rules window lists a rule's compile errors in its drawer, and an error's row takes the caret to it", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->snapshots, processor->bridge, processor->playback.isPlaying, processor->projectTerminal);

    const juce::String brokenSource = "local Walk = {}\nfunction Walk.main(self)\n    local pitch = = 3\nend\nreturn Walk\n";

    const int ruleId = ruleState.activeRuleId;

    RulesBottomPanel*    bottomPanel = nullptr;
    ArsNovaUI::FilePage* shownPage   = nullptr;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    ruleState.setRuleSource(ruleId, brokenSource, nullptr);

    window.openRule(ruleId);

    for (juce::Component* child : window.getChildren()) {
        if (auto* panel = dynamic_cast<RulesBottomPanel*>(child)) {
            bottomPanel = panel;
        }

        if (auto* page = dynamic_cast<ArsNovaUI::FilePage*>(child)) {
            shownPage = page;
        }
    }

    REQUIRE(bottomPanel != nullptr);
    REQUIRE(shownPage != nullptr);
    REQUIRE_FALSE(bottomPanel->errorLogPane.locations.empty());

    const ErrorLogPane::Location firstError = bottomPanel->errorLogPane.locations.front();

    const int errorTotal = static_cast<int>(bottomPanel->errorLogPane.locations.size());

    CHECK(bottomPanel->drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == errorTotal);
    CHECK(bottomPanel->drawer.statusTone == ArsNovaUI::BottomDrawer::StatusTone::Error);
    CHECK(bottomPanel->getBottom() == window.getHeight());

    REQUIRE(bottomPanel->errorLogPane.onNavigateToLocation != nullptr);

    bottomPanel->errorLogPane.onNavigateToLocation(firstError);

    const juce::CodeDocument::Position caret = shownPage->getCaretPos();

    CHECK(caret.getLineNumber() == firstError.line - 1);
    CHECK(caret.getIndexInLine() == firstError.column - 1);
}

TEST_CASE("the rules window reports a rule that fails when it first runs instead of calling it compiled", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRuleState& ruleState = processor->document.traversalRuleState;

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->snapshots, processor->bridge, processor->playback.isPlaying, processor->projectTerminal);

    const juce::String tablelessSource = "local Walk = {}\nfunction Walk.main(self)\nend\n";

    const int ruleId = ruleState.activeRuleId;

    RulesBottomPanel* bottomPanel = nullptr;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    ruleState.setRuleSource(ruleId, tablelessSource, nullptr);

    window.openRule(ruleId);

    for (juce::Component* child : window.getChildren()) {
        if (auto* panel = dynamic_cast<RulesBottomPanel*>(child)) {
            bottomPanel = panel;
        }
    }

    REQUIRE(bottomPanel != nullptr);

    CHECK(bottomPanel->drawer.statusText == "1 error");
}
