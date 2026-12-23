module SequenceTree.Editor;

RulePageCompiler::RulePageCompiler(RuleCompiler& compiler)
    : compiler(compiler)
{
}

void RulePageCompiler::compile(int ruleId, const juce::String& source)
{
    waitingForPause.reset();

    running = compiler.request(ruleId, source);

    if (onStarted != nullptr) {
        onStarted();
    }

    startTimer(RuleCompiler::resultPollMs);
}

void RulePageCompiler::compileAfterPause(int ruleId, const juce::String& source)
{
    running.reset();

    waitingForPause = EditedRule { ruleId, source };

    startTimer(typingPauseMs);
}

void RulePageCompiler::cancel()
{
    stopTimer();

    running.reset();
    waitingForPause.reset();
}

void RulePageCompiler::timerCallback()
{
    if (waitingForPause.has_value()) {
        const EditedRule edited = *waitingForPause;

        compile(edited.ruleId, edited.source);

        return;
    }

    if (running == nullptr || ! running->ready.load(std::memory_order_acquire)) {
        return;
    }

    stopTimer();

    const auto completed = std::move(running);

    if (onCompiled != nullptr) {
        onCompiled(*completed);
    }
}
