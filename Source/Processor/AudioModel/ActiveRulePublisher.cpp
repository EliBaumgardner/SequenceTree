module SequenceTree.Processor;

ActiveRulePublisher::ActiveRulePublisher(TraversalRuleState& traversalRuleState, AudioSnapshotPublisher& snapshots)
    : snapshots         (snapshots),
      traversalRuleState(traversalRuleState)
{
    traversalRuleState.rules  .addListener(this);
    traversalRuleState.folders.addListener(this);
}

ActiveRulePublisher::~ActiveRulePublisher()
{
    stopTimer();

    traversalRuleState.rules  .removeListener(this);
    traversalRuleState.folders.removeListener(this);
}

void ActiveRulePublisher::finishRestore()
{
    const ScriptCompileResult result = compileActiveRule();

    compiler.recentCompilation.reset();
    restoredRuleError.clear();

    if (! result.succeeded()) {
        const RuleProperties failedRule(traversalRuleState.rules.getChildWithProperty(KitUI::CanvasIdentifiers::Id, compiledRuleId));

        const auto error = std::ranges::find(result.diagnostics, ScriptDiagnostic::Severity::Error, &ScriptDiagnostic::severity);

        restoredRuleError = "'" + failedRule.ruleName.get() + "', line " + juce::String(error->line) + ": " + juce::String(error->message);

        snapshots.finishRestore(nullptr, TraversalRuleState::noActiveRuleId);

        return;
    }

    snapshots.finishRestore(result.program, compiledRuleId);

    if (onScriptPublished != nullptr) {
        onScriptPublished(compiledRuleId, *result.program);
    }
}

ScriptCompileResult ActiveRulePublisher::publishActiveTraversalRule()
{
    ScriptCompileResult result = compileActiveRule();

    publishCompiledRule(result);

    return result;
}

void ActiveRulePublisher::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&)
{
    publishChangedTraversalRule();
}

void ActiveRulePublisher::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    publishChangedTraversalRule();
}

void ActiveRulePublisher::valueTreeChildOrderChanged(juce::ValueTree&, int, int)
{
    publishChangedTraversalRule();
}

void ActiveRulePublisher::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const int changedRuleId = tree.getProperty(KitUI::CanvasIdentifiers::Id);
    const int liveRuleId    = traversalRuleState.activeRuleId;

    if (property != ValueTreeIdentifiers::RuleSource) {
        publishChangedTraversalRule();

        return;
    }

    if (changedRuleId == liveRuleId) {
        pendingPublication.reset();

        startTimer(sourceDebounceMs);
    }
}

void ActiveRulePublisher::timerCallback()
{
    const int liveRuleId = traversalRuleState.activeRuleId;

    const juce::String source = traversalRuleState.activeRuleSource();

    stopTimer();

    if (pendingPublication == nullptr) {
        const bool alreadyCompiled = compiledRuleId == liveRuleId && compiledRuleSource == source;

        if (alreadyCompiled) {
            return;
        }

        pendingPublication = compiler.request(liveRuleId, source);

        startTimer(RuleCompiler::resultPollMs);

        return;
    }

    if (!pendingPublication->ready.load(std::memory_order_acquire)) {
        startTimer(RuleCompiler::resultPollMs);

        return;
    }

    auto completed = std::move(pendingPublication);

    if (completed->ruleId != liveRuleId || completed->source != source) {
        return;
    }

    compiledRuleId     = liveRuleId;
    compiledRuleSource = completed->source;

    publishCompiledRule(completed->result);
}

void ActiveRulePublisher::publishCompiledRule(const ScriptCompileResult& result)
{
    if (!result.succeeded()) {
        return;
    }

    compiler.recentCompilation.reset();

    snapshots.publishScript(result.program, compiledRuleId);

    if (onScriptPublished != nullptr) {
        onScriptPublished(compiledRuleId, *result.program);
    }
}

void ActiveRulePublisher::publishChangedTraversalRule()
{
    if (snapshots.restoring) {
        return;
    }

    traversalRuleState.activeRuleId.forceUpdateOfCachedValue();

    const int liveRuleId = traversalRuleState.activeRuleId;

    const juce::String liveRuleSource = traversalRuleState.activeRuleSource();

    if (liveRuleId == compiledRuleId && isTimerRunning()) {
        return;
    }

    if (liveRuleId != compiledRuleId || liveRuleSource != compiledRuleSource) {
        publishActiveTraversalRule();
    }
}

ScriptCompileResult ActiveRulePublisher::compileActiveRule()
{
    stopTimer();

    pendingPublication.reset();

    compiledRuleId     = traversalRuleState.activeRuleId;
    compiledRuleSource = traversalRuleState.activeRuleSource();

    return compileTraversalScript(compiledRuleSource.toStdString());
}
