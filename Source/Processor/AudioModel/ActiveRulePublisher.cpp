module SequenceTree.Processor;

static ScriptCompileResult failedCompilation(const juce::String& reason)
{
    ScriptCompileResult failure;

    failure.diagnostics.push_back({ reason.toStdString() });

    return failure;
}

ActiveRulePublisher::ActiveRulePublisher(TraversalRuleState& traversalRuleState, AudioSnapshotPublisher& snapshots)
    : snapshots         (snapshots),
      compiler          ([](const RuleText& rule, const auto&) { return compileTraversalScript(rule.source.toStdString()); }, failedCompilation),
      traversalRuleState(traversalRuleState)
{
    editedRule.onFinished = [this](const auto& finished) { publishEditedRule(finished->input, finished->output); };
}

void ActiveRulePublisher::finishRestore()
{
    const ScriptCompileResult result = compileActiveRule();

    compiler.recentTicket.reset();
    restoredRuleError.clear();

    if (! result.succeeded()) {
        const RuleProperties failedRule(traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, compiledRuleId));

        const auto error = std::ranges::find(result.diagnostics, ScriptDiagnostic::Severity::Error, &ScriptDiagnostic::severity);

        restoredRuleError = "'" + failedRule.ruleName.get() + "', line " + juce::String(error->line) + ": " + juce::String(error->message);

        snapshots.finishRestore(nullptr, TraversalInfo::noActiveRuleId);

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
    const int changedRuleId = RuleProperties(tree).id;
    const int liveRuleId    = traversalRuleState.activeRuleId;

    if (property != ValueTreeIdentifiers::RuleSource) {
        publishChangedTraversalRule();

        return;
    }

    if (changedRuleId != liveRuleId) {
        return;
    }

    const juce::String source = traversalRuleState.activeRuleSource();

    if (compiledRuleId == liveRuleId && compiledRuleSource == source) {
        editedRule.cancel();

        return;
    }

    editedRule.runAfterPause({ liveRuleId, source });
}

void ActiveRulePublisher::publishEditedRule(const RuleText& rule, const ScriptCompileResult& result)
{
    const int liveRuleId = traversalRuleState.activeRuleId;

    const juce::String source = traversalRuleState.activeRuleSource();

    if (rule.ruleId != liveRuleId || rule.source != source) {
        return;
    }

    compiledRuleId     = liveRuleId;
    compiledRuleSource = source;

    publishCompiledRule(result);
}

void ActiveRulePublisher::publishCompiledRule(const ScriptCompileResult& result)
{
    if (!result.succeeded()) {
        return;
    }

    compiler.recentTicket.reset();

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

    if (liveRuleId == compiledRuleId && editedRule.isPending()) {
        return;
    }

    if (liveRuleId != compiledRuleId || liveRuleSource != compiledRuleSource) {
        publishActiveTraversalRule();
    }
}

ScriptCompileResult ActiveRulePublisher::compileActiveRule()
{
    editedRule.cancel();

    compiledRuleId     = traversalRuleState.activeRuleId;
    compiledRuleSource = traversalRuleState.activeRuleSource();

    return compileTraversalScript(compiledRuleSource.toStdString());
}
