module SequenceTree.Processor;

WorkspaceManifest::WorkspaceManifest(const juce::File& directory, const WorkspaceFiles& files, const TraversalRuleState& traversalRuleState, const juce::ValueTree& patch)
    : directory         (directory),
      files             (files),
      traversalRuleState(traversalRuleState),
      patch             (patch)
{
}

bool WorkspaceManifest::write(const WrittenRules& written) const
{
    const PatchProperties properties(patch);

    const juce::String patchName = properties.patchName;

    const int activeRuleId = traversalRuleState.activeRuleId;

    juce::String activeRuleFile;

    juce::Array<juce::var> ruleEntries;

    for (const auto& [path, rule] : written) {
        const RuleProperties ruleProperties(traversalRuleState.rules.getChildWithProperty(KitUI::CanvasIdentifiers::Id, rule.ruleId));

        const juce::String name = ruleProperties.ruleName;
        const juce::String hash(rule.source.hashCode64());

        if (rule.ruleId == activeRuleId) {
            activeRuleFile = path;
        }

        ruleEntries.add(juce::JSONUtils::makeObject({ { "id", rule.ruleId }, { "name", name }, { "file", path }, { "hash", hash } }));
    }

    const juce::var manifest = juce::JSONUtils::makeObject({ { "patch", patchName }, { "activeRuleId", activeRuleId }, { "activeRuleFile", activeRuleFile }, { "rules", ruleEntries } });

    const juce::String manifestText = juce::JSON::toString(manifest);

    return WorkspaceFiles::writeText(directory.getChildFile(WorkspaceFiles::manifestName), manifestText);
}

WrittenRules WorkspaceManifest::read() const
{
    const juce::var manifest = juce::JSON::parse(directory.getChildFile(WorkspaceFiles::manifestName));

    const juce::Array<juce::var>* entries = manifest["rules"].getArray();

    WrittenRules recorded;

    if (entries == nullptr) {
        return recorded;
    }

    for (const juce::var& entry : *entries) {
        const juce::String path         = entry["file"];
        const juce::String recordedHash = entry["hash"];

        const juce::File file = directory.getChildFile(path);

        if (recordedHash.isEmpty() || !files.isRuleFile(file) || !file.existsAsFile()) {
            continue;
        }

        const juce::String source = file.loadFileAsString();
        const juce::String diskHash(source.hashCode64());

        const int ruleId = entry["id"];

        if (diskHash == recordedHash) {
            recorded[path] = { ruleId, source };
        }
    }

    return recorded;
}
