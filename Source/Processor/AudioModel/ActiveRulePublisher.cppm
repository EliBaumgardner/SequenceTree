export module SequenceTree.Processor:ActiveRulePublisher;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :RuleCompiler;
import :TraversalRuleState;

/*
    ActiveRulePublisher keeps the script that is playing in step with the patch's active traversal
    rule. It listens to TraversalRuleState on the message thread. When the user makes another rule
    active, the rule is compiled and published at once. When the text of the active rule changes,
    ActiveRulePublisher waits for a pause in typing, has RuleCompiler compile the text in the
    background and publishes the script if the rule is still the same.

    AudioSnapshotPublisher hands the script to the audio thread. A rule that does not compile is
    never published, so the last version that compiled keeps playing.

    When another patch is opened, ActiveRulePublisher::finishRestore publishes the new graph and
    the new script together. If the new patch's active rule does not compile, playback uses the
    built-in TraversalRule, and restoredRuleError keeps the message until the editor has shown it.
*/

export class ActiveRulePublisher : private juce::ValueTree::Listener,
                                   private juce::Timer
{
public:

    ActiveRulePublisher(TraversalRuleState& traversalRuleState, AudioSnapshotPublisher& snapshots);
    ~ActiveRulePublisher() override;

    void finishRestore();

    ScriptCompileResult publishActiveTraversalRule();

    using juce::Timer::isTimerRunning;

    std::function<void(int, const ScriptProgram&)> onScriptPublished;

    juce::String restoredRuleError;

    AudioSnapshotPublisher& snapshots;

    RuleCompiler compiler;

private:

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child)                 override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)             override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property)         override;

    void timerCallback() override;

    void publishCompiledRule        (const ScriptCompileResult& result);
    void publishChangedTraversalRule();

    ScriptCompileResult compileActiveRule();

    static constexpr int sourceDebounceMs = 250;

    TraversalRuleState& traversalRuleState;

    std::shared_ptr<RuleCompiler::Compilation> pendingPublication;

    int compiledRuleId = TraversalRuleState::noActiveRuleId;

    juce::String compiledRuleSource;
};
