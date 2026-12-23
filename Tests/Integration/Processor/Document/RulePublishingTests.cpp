import "Libraries/JuceProcessor.h";
import "Libraries/Scripting.h";
import "Support/Catch2.h";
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

    const int ruleId = processor.document.traversalRuleState.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    processor.document.traversalRuleState.setRuleSource(ruleId, sourceWithGlobal, nullptr);

    REQUIRE(processor.snapshots.getPublished()->traversalScript != nullptr);

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    processor.document.traversalRuleState.activeRuleId.setValue(ruleId, nullptr);

    const ScriptProgram* const published = processor.snapshots.getPublished()->traversalScript.get();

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
    const int removedId = ruleState.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    ruleState.setRuleSource(removedId, markedSource, nullptr);
    ruleState.activeRuleId.setValue(removedId, nullptr);

    REQUIRE(processor.snapshots.getPublished()->scriptRuleId == removedId);

    undo.beginNewTransaction();

    ruleState.removeRule(removedId, &undo);

    CHECK(processor.snapshots.getPublished()->scriptRuleId == keptId);

    undo.undo();

    CHECK(processor.snapshots.getPublished()->scriptRuleId == removedId);

    undo.redo();

    CHECK(processor.snapshots.getPublished()->scriptRuleId == keptId);
}

TEST_CASE("loading a patch whose live rule does not compile plays the built-in walk and says why", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor other;

    juce::MemoryBlock brokenState;
    juce::MemoryBlock workingState;

    TraversalRuleState& ruleState = other.document.traversalRuleState;

    processor.getStateInformation(workingState);

    ruleState.setRuleName(ruleState.activeRuleId, "Broken", nullptr);
    ruleState.setRuleSource(ruleState.activeRuleId, "local Traversal = {", nullptr);

    other.getStateInformation(brokenState);

    REQUIRE(processor.snapshots.getPublished()->traversalScript != nullptr);

    const int brokenStateSize  = static_cast<int>(brokenState.getSize());
    const int workingStateSize = static_cast<int>(workingState.getSize());

    processor.setStateInformation(brokenState.getData(), brokenStateSize);

    CHECK(processor.snapshots.getPublished()->traversalScript == nullptr);
    CHECK(processor.activeRule.restoredRuleError.startsWith("'Broken', line 1: "));

    processor.setStateInformation(workingState.getData(), workingStateSize);

    CHECK(processor.snapshots.getPublished()->traversalScript != nullptr);
    CHECK(processor.activeRule.restoredRuleError.isEmpty());
}

TEST_CASE("typing in the live rule publishes its script once the typing pauses", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = markedSource;

    const int liveRuleId       = ruleState.activeRuleId;
    const int pollIntervalMs   = 50;
    const int publishTimeoutMs = 5000;

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleSource(liveRuleId, sourceWithGlobal, nullptr);
    ruleState.setRuleName(liveRuleId, "still editing", nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    const juce::uint32 publishDeadlineMs = juce::Time::getMillisecondCounter() + publishTimeoutMs;

    while (processor.snapshots.getPublished()->traversalScript->generation == generationBefore && juce::Time::getMillisecondCounter() < publishDeadlineMs) {
        juce::Thread::sleep(pollIntervalMs);

        juce::Timer::callPendingTimersSynchronously();
    }

    const ScriptProgram* const published = processor.snapshots.getPublished()->traversalScript.get();

    REQUIRE(published != nullptr);

    CHECK(published->generation != generationBefore);
    CHECK(published->initSharedRef != LUA_NOREF);
}

TEST_CASE("typing in a rule that is not live publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = markedSource;

    const int otherRuleId = ruleState.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleSource(otherRuleId, sourceWithGlobal, nullptr);

    CHECK_FALSE(processor.activeRule.isTimerRunning());

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);
}

TEST_CASE("a rule change that leaves the live rule and its text alone publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const int liveRuleId = ruleState.activeRuleId;

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleName(liveRuleId, "renamed", nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    const int otherRuleId = ruleState.addRule(0, nullptr).getProperty(KitUI::CanvasIdentifiers::Id);
    const int folderId    = ruleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    ruleState.moveRule(otherRuleId, folderId, std::nullopt, nullptr);
    ruleState.moveRule(otherRuleId, 0, liveRuleId, nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    ruleState.removeRule(otherRuleId, nullptr);
    ruleState.removeFolder(folderId, nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);
}
