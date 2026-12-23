module SequenceTree.Processor;

ProjectWorkspaceSync::ProjectWorkspaceSync(TraversalRuleState& ruleState, juce::UndoManager& undo, juce::ValueTree patchTree, juce::File folder)
    : traversalRuleState(ruleState),
      undoManager       (undo),
      patch             (std::move(patchTree)),
      workspace         (directory, folder),
      paths             (directory, ruleState, undo),
      files             (directory, paths),
      manifest          (directory, files, ruleState, patch)
{
    traversalRuleState.rules.addListener(this);
    traversalRuleState.folders.addListener(this);
    patch.addListener(this);
}

ProjectWorkspaceSync::~ProjectWorkspaceSync()
{
    stopTimer();

    traversalRuleState.rules.removeListener(this);
    traversalRuleState.folders.removeListener(this);
    patch.removeListener(this);

    if (opened && workspace.isTemporary(directory)) {
        files.removeWritten(directory, writtenRules);

        WorkspaceDirectory::removeEmptyFolders(directory);
    }
}

void ProjectWorkspaceSync::open()
{
    if (opened) {
        return;
    }

    opened = true;

    project();

    startTimer(tickMs);
}

void ProjectWorkspaceSync::relocate()
{
    if (!opened || workspace.preferredPath(patch) == directory) {
        return;
    }

    readRules();

    moveToPreferredFolder(OtherFiles::Follow);
}

void ProjectWorkspaceSync::beginDocumentReplace()
{
    replacingDocument = true;

    if (opened) {
        readRules();
    }
}

void ProjectWorkspaceSync::endDocumentReplace()
{
    replacingDocument = false;

    if (! opened) {
        return;
    }

    if (workspace.preferredPath(patch) == directory) {
        writeRules();

        return;
    }

    moveToPreferredFolder(OtherFiles::Stay);
}

void ProjectWorkspaceSync::writeRules()
{
    const WrittenRules projected = paths.projectRules();

    WrittenRules recorded;

    if (! opened) {
        return;
    }

    const bool rulesWritten = files.writeRules(projected, writtenRules, recorded);

    writtenRules = std::move(recorded);

    const bool failed = ! rulesWritten || ! manifest.write(writtenRules) || ! files.writeGuide();

    if (failed && ! writeFailed && onExternalChange != nullptr) {
        onExternalChange("could not write every rule file in " + directory.getFullPathName() + "; trying again");
    }

    writePending = failed;
    writeFailed  = failed;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

void ProjectWorkspaceSync::readRules(ReadTiming timing)
{
    const juce::File rulesFolder = directory.getChildFile(WorkspacePaths::rulesFolderName);

    const bool canWait  = timing == ReadTiming::WhenSettled;
    const bool dragging = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();

    const auto stillChanging = [](const WorkspaceFiles::FoundRule& rule) {
        const auto age = juce::Time::currentTimeMillis() - rule.modified.toMilliseconds();

        return age >= 0 && age < writeDelayMs;
    };

    WrittenRules lostRules = writtenRules;

    std::vector<WorkspaceFiles::FoundRule> foundRules;
    std::vector<WorkspaceFiles::FoundRule> newRules;

    if (! opened || (canWait && dragging)) {
        return;
    }

    foundRules = files.findRules(writtenRules);
    lastReadMs = juce::Time::getMillisecondCounter();

    if (canWait && std::ranges::any_of(foundRules, stillChanging)) {
        return;
    }

    compareFoundRules(foundRules, lostRules, newRules);

    const bool everythingLost = ! writtenRules.empty() && lostRules.size() == writtenRules.size() && newRules.empty();

    if (! rulesFolder.isDirectory() || everythingLost) {
        project();

        return;
    }

    matchNewRules(newRules, lostRules);

    for (const auto& [path, rule] : lostRules) {
        removeLostRule(path, rule.ruleId);
    }
}

void ProjectWorkspaceSync::writeReports(const juce::var& diagnostics, const juce::StringArray& consoleLines)
{
    const juce::String diagnosticsText = juce::JSON::toString(diagnostics);
    const juce::String consoleText     = consoleLines.joinIntoString("\n");

    if (! opened) {
        return;
    }

    if (! files.writeReports(diagnosticsText, consoleText) && onExternalChange != nullptr) {
        onExternalChange("Could not save the workspace diagnostics or console.");
    }
}

juce::String ProjectWorkspaceSync::relativePathOf(int ruleId) const
{
    for (const auto& [path, rule] : writtenRules) {
        if (rule.ruleId == ruleId) {
            return path;
        }
    }

    return {};
}

std::vector<std::pair<std::string, std::string>> ProjectWorkspaceSync::environment() const
{
    const PatchProperties properties(patch);

    const juce::String patchName      = properties.patchName;
    const juce::String activeRulePath = relativePathOf(traversalRuleState.activeRuleId);
    const juce::String workspacePath  = directory.getFullPathName();

    return {
        { "SEQUENCETREE_WORKSPACE",   workspacePath.toStdString() },
        { "SEQUENCETREE_PATCH_NAME",  patchName.toStdString() },
        { "SEQUENCETREE_ACTIVE_RULE", activeRulePath.toStdString() }
    };
}

void ProjectWorkspaceSync::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const bool movesFolder = property == ValueTreeIdentifiers::PatchFile || property == ValueTreeIdentifiers::PatchName;

    if (tree != patch) {
        writePending = true;
        lastChangeMs = juce::Time::getMillisecondCounter();

        return;
    }

    if (movesFolder && ! replacingDocument) {
        relocate();
    }
}

void ProjectWorkspaceSync::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&)
{
    writePending = true;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

void ProjectWorkspaceSync::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    writePending = true;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

void ProjectWorkspaceSync::valueTreeChildOrderChanged(juce::ValueTree&, int, int)
{
    writePending = true;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

void ProjectWorkspaceSync::timerCallback()
{
    const juce::uint32 now = juce::Time::getMillisecondCounter();

    const juce::uint32 sinceChangeMs = now - lastChangeMs;
    const juce::uint32 sinceReadMs   = now - lastReadMs;

    juce::uint32 retryDelayMs = writeDelayMs;

    if (writeFailed) {
        retryDelayMs = failedWriteRetryMs;
    }

    if (writePending && sinceChangeMs >= retryDelayMs) {
        writeRules();
    }

    if (sinceReadMs >= readIntervalMs && (! writePending || writeFailed)) {
        readRules(ReadTiming::WhenSettled);
    }
}

void ProjectWorkspaceSync::moveToPreferredFolder(OtherFiles otherFiles)
{
    const WrittenRules previousRules = writtenRules;

    const juce::File previousDirectory = directory;

    const bool moved = project() && previousDirectory != directory;

    if (moved && workspace.isTemporary(previousDirectory)) {
        files.removeWritten(previousDirectory, previousRules);

        if (otherFiles == OtherFiles::Follow) {
            WorkspaceDirectory::moveRemaining(previousDirectory, directory);
        }

        WorkspaceDirectory::removeEmptyFolders(previousDirectory);
    }

    if (onDirectoryChanged != nullptr) {
        onDirectoryChanged();
    }
}

void ProjectWorkspaceSync::compareFoundRules(const std::vector<WorkspaceFiles::FoundRule>& foundRules, WrittenRules& lostRules, std::vector<WorkspaceFiles::FoundRule>& newRules)
{
    for (const WorkspaceFiles::FoundRule& found : foundRules) {
        const auto written = writtenRules.find(found.path);

        lostRules.erase(found.path);

        if (written == writtenRules.end()) {
            newRules.push_back(found);
        }
        else if (written->second.source != found.source) {
            applyEdit(found, written->second);
        }
    }
}

void ProjectWorkspaceSync::matchNewRules(const std::vector<WorkspaceFiles::FoundRule>& newRules, WrittenRules& lostRules)
{
    for (const WorkspaceFiles::FoundRule& found : newRules) {
        const auto sameText = [&found](const std::pair<const juce::String, WrittenRule>& lost) { return lost.second.source == found.source; };
        const auto renamed  = std::find_if(lostRules.begin(), lostRules.end(), sameText);

        if (renamed == lostRules.end()) {
            addFoundRule(found);

            continue;
        }

        renameFoundRule(found, renamed->first, renamed->second.ruleId);

        lostRules.erase(renamed);
    }
}

void ProjectWorkspaceSync::applyEdit(const WorkspaceFiles::FoundRule& found, const WrittenRule& written)
{
    const int ruleId = written.ruleId;

    const juce::String message = "reloaded " + found.path + " from the workspace";

    undoManager.beginNewTransaction("External edit: " + ruleName(ruleId));

    traversalRuleState.setRuleSource(ruleId, found.source, &undoManager);

    writtenRules[found.path].source = found.source;

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::addFoundRule(const WorkspaceFiles::FoundRule& found)
{
    const juce::String name    = directory.getChildFile(found.path).getFileNameWithoutExtension();
    const juce::String message = "added " + found.path + " from the workspace";

    int folderId = rootFolderId;
    int ruleId   = TraversalRuleState::noActiveRuleId;

    undoManager.beginNewTransaction("External edit: " + name);

    folderId = paths.folderForPath(found.path);
    ruleId   = traversalRuleState.addRule(folderId, &undoManager).getProperty(KitUI::CanvasIdentifiers::Id);

    traversalRuleState.setRuleName(ruleId, name, &undoManager);
    traversalRuleState.setRuleSource(ruleId, found.source, &undoManager);

    writtenRules[found.path] = { ruleId, found.source };

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::renameFoundRule(const WorkspaceFiles::FoundRule& found, const juce::String& lostPath, int ruleId)
{
    const juce::String name    = directory.getChildFile(found.path).getFileNameWithoutExtension();
    const juce::String message = "moved " + lostPath + " to " + found.path + " in the workspace";

    const RuleProperties properties(traversalRuleState.rules.getChildWithProperty(KitUI::CanvasIdentifiers::Id, ruleId));

    const int currentFolderId = properties.folderId;

    int folderId = rootFolderId;

    undoManager.beginNewTransaction("External edit: move " + ruleName(ruleId));

    folderId = paths.folderForPath(found.path);

    if (folderId != currentFolderId) {
        traversalRuleState.moveRule(ruleId, folderId, std::nullopt, &undoManager);
    }

    traversalRuleState.setRuleName(ruleId, name, &undoManager);

    writtenRules.erase(lostPath);

    writtenRules[found.path] = { ruleId, found.source };

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::removeLostRule(const juce::String& path, int ruleId)
{
    const juce::String message = "removed " + path + " from the workspace";

    const int ruleCount = traversalRuleState.rules.getNumChildren();

    if (ruleCount <= 1) {
        writePending = true;
        lastChangeMs = juce::Time::getMillisecondCounter();

        return;
    }

    undoManager.beginNewTransaction("External edit: remove " + ruleName(ruleId));

    traversalRuleState.removeRule(ruleId, &undoManager);

    writtenRules.erase(path);

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

bool ProjectWorkspaceSync::project()
{
    workspace.acquire(patch);

    writtenRules.clear();
    files.readCache.clear();

    const auto rulesFolder = directory.getChildFile(WorkspacePaths::rulesFolderName);

    if (directory.isSymbolicLink() || rulesFolder.isSymbolicLink() || rulesFolder.createDirectory().failed()) {
        if (onExternalChange != nullptr) {
            onExternalChange("Could not open the rules folder.");
        }

        return false;
    }

    writtenRules = manifest.read();

    writeRules();

    return ! writeFailed;
}

juce::String ProjectWorkspaceSync::ruleName(int ruleId) const
{
    const juce::ValueTree rule = traversalRuleState.rules.getChildWithProperty(KitUI::CanvasIdentifiers::Id, ruleId);

    const RuleProperties properties(rule);

    return properties.ruleName;
}
