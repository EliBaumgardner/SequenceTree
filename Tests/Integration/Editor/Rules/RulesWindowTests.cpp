#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Editors/FilePage.h>
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Editor/Rules/BottomPanel/RulesBottomPanel.h"
#include "Processor/Document/TraversalRuleState.h"
#include "Processor/PluginProcessor.h"
#include "Support/ProcessorHarness.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

TEST_CASE("the traversal rules window titlebar over the side panel is the panel colour from edge to edge", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    TraversalRulesWindow window(lookAndFeel, processor->document, processor->snapshots, processor->bridge, processor->playback.isPlaying, processor->projectTerminal);

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    const juce::Image image = window.createComponentSnapshot(window.getLocalBounds(), true, 1.0f);

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    const int outlineThickness = 1;
    const int headerRow        = outlineThickness;
    const int belowBarRow      = ArsNovaUI::Theme::barHeight + 1;

    int sideEdge = outlineThickness;

    while (sideEdge < pixels.width && pixels.getPixelColour(sideEdge, belowBarRow) == lookAndFeel.surfaceColour) {
        ++sideEdge;
    }

    REQUIRE(sideEdge > outlineThickness);

    for (int column = outlineThickness; column < sideEdge; ++column) {
        INFO("column " << column);

        CHECK(pixels.getPixelColour(column, headerRow) == lookAndFeel.surfaceColour);
    }
}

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

    const juce::String brokenSource = "class Walk : defaultTraversal\n{\npublic:\n    void main()\n    {\n        missingName = 3;\n    }\n};\n";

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
