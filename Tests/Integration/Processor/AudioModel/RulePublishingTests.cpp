import "JuceKit/JuceProcessor.h";
import "Libraries/Scripting.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

static const char* const markedSource = "local Traversal = {}\n"
                                        "function Traversal.initShared(shared) shared.marker = 3 end\n"
                                        "return Traversal\n";

TEST_CASE("making another rule live publishes its script with no rules window open", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    const std::string sourceWithGlobal = markedSource;

    const int ruleId = processor.document.traversalRuleState.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    processor.document.traversalRuleState.setRuleSource(ruleId, sourceWithGlobal, JuceKit::Edit::untracked);

    REQUIRE(processor.snapshots.handOff.published->traversalScript != nullptr);

    const std::uint64_t generationBefore = processor.snapshots.handOff.published->traversalScript->generation;

    processor.document.traversalRuleState.activeRuleId.setValue(ruleId, nullptr);

    const ScriptProgram* const published = processor.snapshots.handOff.published->traversalScript.get();

    REQUIRE(published != nullptr);

    CHECK(published->generation != generationBefore);
    CHECK(published->initSharedRef != LUA_NOREF);
}

TEST_CASE("undoing and redoing the removal of the live rule publishes the rule that is live after each", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;
    juce::UndoManager&  undo      = processor.document.undoManager;

    const int keptId    = ruleState.activeRuleId;
    const int removedId = ruleState.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleSource(removedId, markedSource, JuceKit::Edit::untracked);
    ruleState.activeRuleId.setValue(removedId, nullptr);

    REQUIRE(processor.snapshots.handOff.published->scriptRuleId == removedId);

    undo.beginNewTransaction();

    ruleState.removeRule(removedId, JuceKit::Edit::join(undo));

    CHECK(processor.snapshots.handOff.published->scriptRuleId == keptId);

    undo.undo();

    CHECK(processor.snapshots.handOff.published->scriptRuleId == removedId);

    undo.redo();

    CHECK(processor.snapshots.handOff.published->scriptRuleId == keptId);
}

TEST_CASE("loading a patch whose live rule does not compile plays the built-in walk and says why", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor other;

    juce::MemoryBlock brokenState;
    juce::MemoryBlock workingState;

    TraversalRuleState& ruleState = other.document.traversalRuleState;

    processor.getStateInformation(workingState);

    ruleState.setRuleName(ruleState.activeRuleId, "Broken", JuceKit::Edit::untracked);
    ruleState.setRuleSource(ruleState.activeRuleId, "local Traversal = {", JuceKit::Edit::untracked);

    other.getStateInformation(brokenState);

    REQUIRE(processor.snapshots.handOff.published->traversalScript != nullptr);

    const int brokenStateSize  = static_cast<int>(brokenState.getSize());
    const int workingStateSize = static_cast<int>(workingState.getSize());

    processor.setStateInformation(brokenState.getData(), brokenStateSize);

    CHECK(processor.snapshots.handOff.published->traversalScript == nullptr);
    CHECK(processor.activeRule.restoredRuleError.startsWith("'Broken', line 1: "));

    processor.setStateInformation(workingState.getData(), workingStateSize);

    CHECK(processor.snapshots.handOff.published->traversalScript != nullptr);
    CHECK(processor.activeRule.restoredRuleError.isEmpty());
}

TEST_CASE("typing in the live rule publishes its script once the typing pauses", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = markedSource;

    const int liveRuleId       = ruleState.activeRuleId;
    const int publishTimeoutMs = 5000;

    const std::uint64_t generationBefore = processor.snapshots.handOff.published->traversalScript->generation;

    ruleState.setRuleSource(liveRuleId, sourceWithGlobal, JuceKit::Edit::untracked);
    ruleState.setRuleName(liveRuleId, "still editing", JuceKit::Edit::untracked);

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);

    const auto isPublished = [&processor, generationBefore] { return processor.snapshots.handOff.published->traversalScript->generation != generationBefore; };

    REQUIRE(JuceKit::MessageLoop::pumpUntil(isPublished, publishTimeoutMs));

    const ScriptProgram* const published = processor.snapshots.handOff.published->traversalScript.get();

    REQUIRE(published != nullptr);

    CHECK(published->generation != generationBefore);
    CHECK(published->initSharedRef != LUA_NOREF);
}

TEST_CASE("typing in a rule that is not live publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = markedSource;

    const int otherRuleId = ruleState.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::uint64_t generationBefore = processor.snapshots.handOff.published->traversalScript->generation;

    ruleState.setRuleSource(otherRuleId, sourceWithGlobal, JuceKit::Edit::untracked);

    CHECK_FALSE(processor.activeRule.editedRule.isPending());

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);
}

TEST_CASE("a rule change that leaves the live rule and its text alone publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const int liveRuleId = ruleState.activeRuleId;

    const std::uint64_t generationBefore = processor.snapshots.handOff.published->traversalScript->generation;

    ruleState.setRuleName(liveRuleId, "renamed", JuceKit::Edit::untracked);

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);

    const int otherRuleId = ruleState.addRule(0, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int folderId    = ruleState.addFolder(0, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);

    ruleState.moveRule(otherRuleId, folderId, std::nullopt, JuceKit::Edit::untracked);
    ruleState.moveRule(otherRuleId, 0, liveRuleId, JuceKit::Edit::untracked);

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);

    ruleState.removeRule(otherRuleId, JuceKit::Edit::untracked);
    ruleState.removeFolder(folderId, JuceKit::Edit::untracked);

    CHECK(processor.snapshots.handOff.published->traversalScript->generation == generationBefore);
}
