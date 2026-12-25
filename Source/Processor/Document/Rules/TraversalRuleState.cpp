module SequenceTree.Processor;

TraversalRuleState::TraversalRuleState()
{
    rules   = juce::ValueTree(ValueTreeIdentifiers::TraversalRules);
    folders = juce::ValueTree(ValueTreeIdentifiers::TraversalRuleFolders);

    activeRuleId.referTo(rules, ValueTreeIdentifiers::ActiveRuleId, nullptr, TraversalInfo::noActiveRuleId);
}

juce::ValueTree TraversalRuleState::addRule(int folderId, JuceKit::Edit edit)
{
    juce::ValueTree rule {ValueTreeIdentifiers::TraversalRuleData};

    RuleProperties properties(rule);

    ++ruleIdIncrement;

    const juce::String ruleName = "rule " + juce::String(ruleIdIncrement);

    properties.id.setValue(ruleIdIncrement, edit);

    properties.ruleName  .setValue(ruleName,                       edit);
    properties.ruleSource.setValue(defaultTraversalScriptSource(), edit);
    properties.folderId  .setValue(folderId,                       edit);

    rules.addChild(rule, -1, edit);

    return rule;
}

juce::ValueTree TraversalRuleState::addFolder(int parentFolderId, JuceKit::Edit edit)
{
    juce::ValueTree folder {ValueTreeIdentifiers::TraversalRuleFolder};

    FolderProperties properties(folder);

    ++folderIdIncrement;

    const juce::String folderName = "folder " + juce::String(folderIdIncrement);

    properties.folderId      .setValue(folderIdIncrement, edit);
    properties.folderName    .setValue(folderName,        edit);
    properties.parentFolderId.setValue(parentFolderId,    edit);

    folders.addChild(folder, -1, edit);

    return folder;
}

void TraversalRuleState::removeRule(int ruleId, JuceKit::Edit edit)
{
    juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    int replacementId = TraversalInfo::noActiveRuleId;

    if (! rule.isValid()) {
        return;
    }

    rules.removeChild(rule, edit);

    if (activeRuleId != ruleId) {
        return;
    }

    const juce::ValueTree replacement = rules.getChild(0);

    if (replacement.isValid()) {
        replacementId = RuleProperties(replacement).id;
    }

    activeRuleId.setValue(replacementId, edit);
}

void TraversalRuleState::removeFolder(int folderId, JuceKit::Edit edit)
{
    const juce::ValueTree folder = folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId);

    const FolderProperties properties(folder);

    const int liveRuleId = activeRuleId;
    const int parentId   = properties.parentFolderId;

    std::vector<int> removedFolderIds;
    std::vector<int> removedRuleIds;

    if (! folder.isValid()) {
        return;
    }

    for (int i = 0; i < folders.getNumChildren(); ++i) {
        const FolderProperties child(folders.getChild(i));

        const int id = child.folderId;

        if (isInsideFolder(id, folderId)) {
            removedFolderIds.push_back(id);
        }
    }

    for (int i = 0; i < rules.getNumChildren(); ++i) {
        juce::ValueTree rule = rules.getChild(i);

        RuleProperties ruleProperties(rule);

        const int ruleId       = RuleProperties(rule).id;
        const int ruleFolderId = ruleProperties.folderId;

        if (! isInsideFolder(ruleFolderId, folderId)) {
            continue;
        }

        if (ruleId == liveRuleId) {
            ruleProperties.folderId.setValue(parentId, edit);

            continue;
        }

        removedRuleIds.push_back(ruleId);
    }

    for (int removedId : removedRuleIds) {
        rules.removeChild(rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, removedId), edit);
    }

    for (int removedId : removedFolderIds) {
        folders.removeChild(folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, removedId), edit);
    }
}

void TraversalRuleState::setRuleSource(int ruleId, const juce::String& source,
                                       JuceKit::Edit edit)
{
    juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    RuleProperties properties(rule);

    if (rule.isValid()) {
        properties.ruleSource.setValue(source, edit);
    }
}

void TraversalRuleState::setRuleName(int ruleId, const juce::String& name, JuceKit::Edit edit)
{
    juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    RuleProperties properties(rule);

    if (rule.isValid()) {
        properties.ruleName.setValue(name, edit);
    }
}

void TraversalRuleState::setFolderName(int folderId, const juce::String& name, JuceKit::Edit edit)
{
    juce::ValueTree folder = folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId);

    FolderProperties properties(folder);

    if (folder.isValid()) {
        properties.folderName.setValue(name, edit);
    }
}

void TraversalRuleState::moveRule(int ruleId, int folderId, std::optional<int> beforeRuleId, JuceKit::Edit edit)
{
    juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);
    juce::ValueTree anchor;

    RuleProperties properties(rule);

    int targetIndex = rules.getNumChildren() - 1;

    if (beforeRuleId.has_value()) {
        anchor = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, *beforeRuleId);
    }

    if (! rule.isValid() || beforeRuleId == ruleId) {
        return;
    }

    if (anchor.isValid()) {
        targetIndex = rules.indexOf(anchor);

        if (rules.indexOf(rule) < targetIndex) {
            --targetIndex;
        }
    }

    properties.folderId.setValue(folderId, edit);

    rules.moveChild(rules.indexOf(rule), targetIndex, edit);
}

void TraversalRuleState::moveFolder(int folderId, int parentFolderId, std::optional<int> beforeFolderId, JuceKit::Edit edit)
{
    juce::ValueTree folder = folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId);
    juce::ValueTree anchor;

    FolderProperties properties(folder);

    int targetIndex = folders.getNumChildren() - 1;

    if (beforeFolderId.has_value()) {
        anchor = folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, *beforeFolderId);
    }

    if (! folder.isValid() || beforeFolderId == folderId || isInsideFolder(parentFolderId, folderId)) {
        return;
    }

    if (anchor.isValid()) {
        targetIndex = folders.indexOf(anchor);

        if (folders.indexOf(folder) < targetIndex) {
            --targetIndex;
        }
    }

    properties.parentFolderId.setValue(parentFolderId, edit);

    folders.moveChild(folders.indexOf(folder), targetIndex, edit);
}

void TraversalRuleState::ensureDefaultRule()
{
    if (rules.getNumChildren() == 0) {
        addRule(0, JuceKit::Edit::untracked);
    }

    const int liveRuleId  = activeRuleId;
    const int firstRuleId = RuleProperties(rules.getChild(0)).id;

    const juce::ValueTree activeRule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, liveRuleId);

    if (! activeRule.isValid()) {
        activeRuleId.setValue(firstRuleId, JuceKit::Edit::untracked);
    }
}

void TraversalRuleState::replaceState(const juce::ValueTree& restoredRules, const juce::ValueTree& restoredFolders)
{
    juce::ValueTree restoredRulesTree = restoredRules;

    rules.removeAllChildren(JuceKit::Edit::untracked);
    rules.removeAllProperties(JuceKit::Edit::untracked);

    folders.removeAllChildren(JuceKit::Edit::untracked);

    for (int i = 0; i < restoredFolders.getNumChildren(); ++i) {
        folders.addChild(restoredFolders.getChild(i).createCopy(), -1, JuceKit::Edit::untracked);
    }

    for (int i = 0; i < restoredRules.getNumChildren(); ++i) {
        rules.addChild(restoredRules.getChild(i).createCopy(), -1, JuceKit::Edit::untracked);
    }

    const RuleListProperties restoredList(restoredRulesTree);

    if (! restoredList.activeRuleId.isUsingDefault()) {
        activeRuleId.setValue(restoredList.activeRuleId, JuceKit::Edit::untracked);
    }

    ruleIdIncrement = 0;

    for (int i = 0; i < rules.getNumChildren(); ++i) {
        const int id = RuleProperties(rules.getChild(i)).id;

        if (id > ruleIdIncrement) {
            ruleIdIncrement = id;
        }
    }

    folderIdIncrement = 0;

    for (int i = 0; i < folders.getNumChildren(); ++i) {
        const FolderProperties folder(folders.getChild(i));

        const int id = folder.folderId;

        if (id > folderIdIncrement) {
            folderIdIncrement = id;
        }
    }
}

bool TraversalRuleState::isInsideFolder(int folderId, int ancestorId) const
{
    int current = folderId;

    for (int step = 0; step <= folders.getNumChildren() && current > 0; ++step) {
        const FolderProperties folder(folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, current));

        if (current == ancestorId) {
            return true;
        }

        current = folder.parentFolderId;
    }

    return false;
}

int TraversalRuleState::folderOfRule(int ruleId) const
{
    const RuleProperties rule(rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId));

    const int folderId = rule.folderId;

    if (folderId > 0 && folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId).isValid()) {
        return folderId;
    }

    return 0;
}

int TraversalRuleState::parentOfFolder(int folderId) const
{
    const FolderProperties folder(folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId));

    const int parentId = folder.parentFolderId;

    if (parentId > 0 && folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, parentId).isValid()) {
        return parentId;
    }

    return 0;
}

int TraversalRuleState::countRulesInside(int folderId) const
{
    int count = 0;

    for (int i = 0; i < rules.getNumChildren(); ++i) {
        const int ruleId = RuleProperties(rules.getChild(i)).id;

        if (isInsideFolder(folderOfRule(ruleId), folderId)) {
            ++count;
        }
    }

    return count;
}

juce::String TraversalRuleState::activeRuleSource() const
{
    const int liveRuleId = activeRuleId;

    const juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, liveRuleId);

    const RuleProperties properties(rule);

    if (! rule.isValid()) {
        return {};
    }

    return properties.ruleSource;
}

juce::StringArray TraversalRuleState::pathOf(int ruleId) const
{
    const juce::ValueTree rule = rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    const RuleProperties properties(rule);

    juce::StringArray segments;

    int folderId = folderOfRule(ruleId);

    if (! rule.isValid()) {
        return segments;
    }

    segments.add(properties.ruleName);

    for (int step = 0; step <= folders.getNumChildren() && folderId > 0; ++step) {
        const FolderProperties folder(folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId));

        segments.insert(0, folder.folderName);

        folderId = parentOfFolder(folderId);
    }

    return segments;
}
