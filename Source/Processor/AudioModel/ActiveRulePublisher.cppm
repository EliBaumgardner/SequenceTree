export module SequenceTree.Processor:ActiveRulePublisher;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :AudioSnapshotPublisher;
import :TraversalRuleState;

/*
    ActiveRulePublisher decides which compiled Luau rule directs playback. While the user types,
    the last working program keeps playing until the current text compiles. If a newly loaded
    patch has a broken rule, playback uses the built-in branch selection. Keeping the previous
    program would let one patch's script control another patch's notes.
*/

export struct RuleText
{
    bool operator==(const RuleText&) const = default;

    int ruleId = TraversalInfo::noActiveRuleId;

    juce::String source;
};

export class ActiveRulePublisher : private juce::ValueTree::Listener
{
public:

    ActiveRulePublisher(TraversalRuleState& traversalRuleState, AudioSnapshotPublisher& snapshots);

    void finishRestore();

    ScriptCompileResult publishActiveTraversalRule();

    std::function<void(int, const ScriptProgram&)> onScriptPublished;

    juce::String restoredRuleError;

    AudioSnapshotPublisher& snapshots;

    JuceKit::JobQueue<RuleText, ScriptCompileResult> compiler;

    JuceKit::LatestJob<RuleText, ScriptCompileResult> editedRule { compiler };

private:

    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child)                 override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)             override;
    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property)         override;

    void publishEditedRule          (const RuleText& rule, const ScriptCompileResult& result);
    void publishCompiledRule        (const ScriptCompileResult& result);
    void publishChangedTraversalRule();

    ScriptCompileResult compileActiveRule();

    TraversalRuleState& traversalRuleState;

    int compiledRuleId = TraversalInfo::noActiveRuleId;

    juce::String compiledRuleSource;

    JuceKit::TreeWatcher rulesWatcher   { *this, traversalRuleState.rules };
    JuceKit::TreeWatcher foldersWatcher { *this, traversalRuleState.folders };
};
