export module SequenceTree.Processor:RuleCompiler;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :TraversalRuleState;

/*
    RuleCompiler compiles traversal rules on a background thread, so that typing in the rules
    window never waits for the compiler. RuleCompiler::request returns a Compilation at once. Its
    ready flag becomes true when result can be read, and the caller checks the flag every
    resultPollMs.

    ActiveRulePublisher requests the rule that is playing and TraversalRulesWindow the rule on
    screen, which are often the same text, so a second request for the text compiled last shares
    the first one's Compilation. A Compilation nobody holds any more is skipped.
*/

export class RuleCompiler
{
public:

    struct Compilation;

    RuleCompiler() = default;
    ~RuleCompiler();

    std::shared_ptr<Compilation> request(int ruleId, const juce::String& source);

    struct Compilation
    {
        int ruleId = TraversalRuleState::noActiveRuleId;

        juce::String source;

        ScriptCompileResult result;

        std::atomic<bool> ready { false };
    };

    static constexpr int resultPollMs = 10;

    std::weak_ptr<Compilation> recentCompilation;

private:

    std::unique_ptr<juce::ThreadPool> compilerThread;
};
