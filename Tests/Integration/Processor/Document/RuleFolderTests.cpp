import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

TEST_CASE("Removing a rule folder removes the folders and rules inside it but keeps the live rule", "[rules]")
{
    TraversalRuleState state;

    const int outerId = state.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId = state.addFolder(outerId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int keptId  = state.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int liveId  = state.addRule(innerId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int goneId  = state.addRule(outerId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    state.rules.setProperty(ValueTreeIdentifiers::ActiveRuleId, liveId, nullptr);

    state.removeFolder(outerId, JuceKit::Edit::untracked);

    REQUIRE(state.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, liveId).isValid());

    CHECK_FALSE(state.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, goneId).isValid());

    CHECK(state.folders.getNumChildren() == 0);
    CHECK(state.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, keptId).isValid());
    CHECK(static_cast<int>(state.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, liveId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);
}

TEST_CASE("Moving rules and folders keeps their order and never puts a folder inside itself", "[rules]")
{
    TraversalRuleState state;

    const int folderId = state.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int childId  = state.addFolder(folderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int firstId  = state.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int movedId  = state.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    state.addRule(0, JuceKit::Edit::untracked);
    state.moveRule(movedId, folderId, firstId, JuceKit::Edit::untracked);

    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);

    state.moveRule(movedId, 0, std::nullopt, JuceKit::Edit::untracked);

    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(JuceKit::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);

    state.moveFolder(folderId, childId, std::nullopt, JuceKit::Edit::untracked);

    CHECK(static_cast<int>(state.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId).getProperty(ValueTreeIdentifiers::FolderParentId)) == 0);
    CHECK(state.isInsideFolder(childId, folderId));

    CHECK_FALSE(state.isInsideFolder(folderId, childId));
    CHECK_FALSE(state.isInsideFolder(0, folderId));
}

TEST_CASE("A rule's folder, its path and a folder's rule count follow the folders, and a missing folder counts as the top level", "[rules]")
{
    TraversalRuleState state;

    const int outerId  = state.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId  = state.addFolder(outerId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int nestedId = state.addRule(innerId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int strayId  = state.addRule(99, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    state.addRule(outerId, JuceKit::Edit::untracked);
    state.setFolderName(outerId, "outer", JuceKit::Edit::untracked);
    state.setFolderName(innerId, "inner", JuceKit::Edit::untracked);
    state.setRuleName(nestedId, "nested", JuceKit::Edit::untracked);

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

    const int folderId = original.document.traversalRuleState.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = original.document.traversalRuleState.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    original.document.traversalRuleState.setFolderName(folderId, "Walks", JuceKit::Edit::untracked);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    REQUIRE(restored.document.traversalRuleState.folders.getNumChildren() == 1);

    CHECK(restored.document.traversalRuleState.folders.getChild(0).getProperty(ValueTreeIdentifiers::FolderName).toString() == "Walks");
    CHECK(static_cast<int>(restored.document.traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);
    CHECK(static_cast<int>(restored.document.traversalRuleState.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId)) == folderId + 1);
}
