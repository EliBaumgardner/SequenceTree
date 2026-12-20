#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_data_structures/juce_data_structures.h>

import SequenceTree.Core;
import SequenceTree.Processor;
import std;

TEST_CASE("Removing a rule folder removes the folders and rules inside it but keeps the live rule", "[rules]")
{
    TraversalRuleState state;

    const int outerId = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId = state.addFolder(outerId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int keptId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int liveId  = state.addRule(innerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int goneId  = state.addRule(outerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.rules.setProperty(ValueTreeIdentifiers::ActiveRuleId, liveId, nullptr);

    state.removeFolder(outerId, nullptr);

    REQUIRE(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, liveId).isValid());

    CHECK_FALSE(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, goneId).isValid());

    CHECK(state.folders.getNumChildren() == 0);
    CHECK(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, keptId).isValid());
    CHECK(static_cast<int>(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, liveId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);
}

TEST_CASE("Moving rules and folders keeps their order and never puts a folder inside itself", "[rules]")
{
    TraversalRuleState state;

    const int folderId = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int childId  = state.addFolder(folderId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int firstId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int movedId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.addRule(0, nullptr);
    state.moveRule(movedId, folderId, firstId, nullptr);

    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(ArsNovaUI::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);

    state.moveRule(movedId, 0, std::nullopt, nullptr);

    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(ArsNovaUI::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);

    state.moveFolder(folderId, childId, std::nullopt, nullptr);

    CHECK(static_cast<int>(state.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId).getProperty(ValueTreeIdentifiers::FolderParentId)) == 0);
    CHECK(state.isInsideFolder(childId, folderId));

    CHECK_FALSE(state.isInsideFolder(folderId, childId));
    CHECK_FALSE(state.isInsideFolder(0, folderId));
}

TEST_CASE("A rule's folder, its path and a folder's rule count follow the folders, and a missing folder counts as the top level", "[rules]")
{
    TraversalRuleState state;

    const int outerId  = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId  = state.addFolder(outerId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int nestedId = state.addRule(innerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int strayId  = state.addRule(99, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.addRule(outerId, nullptr);
    state.setFolderName(outerId, "outer", nullptr);
    state.setFolderName(innerId, "inner", nullptr);
    state.setRuleName(nestedId, "nested", nullptr);

    CHECK(state.folderOfRule(nestedId) == innerId);
    CHECK(state.folderOfRule(strayId) == 0);
    CHECK(state.parentOfFolder(innerId) == outerId);
    CHECK(state.parentOfFolder(outerId) == 0);
    CHECK(state.countRulesInside(outerId) == 2);
    CHECK(state.countRulesInside(innerId) == 1);
    CHECK(state.pathOf(nestedId) == juce::StringArray { "outer", "inner", "nested" });
    CHECK(state.pathOf(strayId).size() == 1);
}

TEST_CASE("Rule folders are saved with the plugin state and restored", "[rules]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    const int folderId = original.document.traversalRuleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = original.document.traversalRuleState.addRule(folderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    original.document.traversalRuleState.setFolderName(folderId, "Walks", nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    REQUIRE(restored.document.traversalRuleState.folders.getNumChildren() == 1);

    CHECK(restored.document.traversalRuleState.folders.getChild(0).getProperty(ValueTreeIdentifiers::FolderName).toString() == "Walks");
    CHECK(static_cast<int>(restored.document.traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, ruleId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);
    CHECK(static_cast<int>(restored.document.traversalRuleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId)) == folderId + 1);
}
