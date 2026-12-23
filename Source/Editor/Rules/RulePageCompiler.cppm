export module SequenceTree.Editor:RulePageCompiler;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    RulePageCompiler checks the rule shown in TraversalRulesWindow while the user types. After an
    edit, RulePageCompiler::compileAfterPause waits until the typing pauses, so half a word is not
    reported as an error. RulePageCompiler::compile starts at once, for example when the user opens
    another rule. RuleCompiler does the compiling on its own thread.

    onStarted runs when a check begins and onCompiled when its result is there. A new check
    replaces the one before it, whose result is then never reported.
*/

class RulePageCompiler : private juce::Timer
{
public:

    explicit RulePageCompiler(RuleCompiler& compiler);

    void compile          (int ruleId, const juce::String& source);
    void compileAfterPause(int ruleId, const juce::String& source);
    void cancel           ();

    static constexpr int typingPauseMs = 250;

    std::function<void()> onStarted;

    std::function<void(const RuleCompiler::Compilation&)> onCompiled;

private:

    void timerCallback() override;

    struct EditedRule
    {
        int ruleId = TraversalRuleState::noActiveRuleId;

        juce::String source;
    };

    RuleCompiler& compiler;

    std::optional<EditedRule> waitingForPause;

    std::shared_ptr<RuleCompiler::Compilation> running;
};
