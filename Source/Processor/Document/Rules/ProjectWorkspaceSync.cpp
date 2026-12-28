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
}

ProjectWorkspaceSync::~ProjectWorkspaceSync()
{
    const auto holdsOutsideText = [](const auto& written) { return written.second.origin == TextOrigin::Outside; };

    stopTimer();

    if (opened && workspace.isTemporary(directory)) {
        std::erase_if(writtenRules, holdsOutsideText);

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

    for (const juce::String& keptPath : files.keptPaths) {
        if (onExternalChange != nullptr) {
            onExternalChange("kept the text written outside in " + keptPath + " before its rule file was replaced");
        }
    }

    files.keptPaths.clear();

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

    std::set<juce::String> stillMissing;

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
        if (missingPaths.contains(path)) {
            removeLostRule(path, rule.ruleId);
        }
        else {
            stillMissing.insert(path);
        }
    }

    missingPaths = std::move(stillMissing);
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
    const juce::String patchName      = patch[JuceKit::PatchIdentifiers::PatchName];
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
    const juce::String savedVersion = patch[JuceKit::PatchIdentifiers::FileVersion].toString();

    const bool movesFolder = property == JuceKit::PatchIdentifiers::PatchFile || property == JuceKit::PatchIdentifiers::PatchName;
    const bool saved       = property == JuceKit::PatchIdentifiers::FileVersion && savedVersion.isNotEmpty();

    if (tree != patch) {
        writePending = true;
        lastChangeMs = juce::Time::getMillisecondCounter();

        return;
    }

    if (saved) {
        for (auto& [path, written] : writtenRules) {
            const juce::ValueTree rule = JuceKit::CanvasTree::withId(traversalRuleState.rules, written.ruleId);

            const RuleProperties properties(rule);

            if (rule.isValid() && properties.ruleSource.get() == written.source) {
                written.origin = TextOrigin::SequenceTree;
                writePending   = true;
            }
        }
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

    const juce::String folderExtension = WorkspaceDirectory::folderExtension;
    const juce::String previousPath    = directory.getFullPathName();

    const juce::File previousDirectory = directory;

    const int extensionLength = folderExtension.length();

    bool patchFileGone = false;

    if (previousPath.endsWith(folderExtension)) {
        const juce::String patchPath = previousPath.dropLastCharacters(extensionLength);

        patchFileGone = ! juce::File::isAbsolutePath(patchPath) || ! juce::File(patchPath).existsAsFile();
    }

    const bool followsRenamedPatch = patchFileGone && otherFiles == OtherFiles::Follow;
    const bool moved               = project() && previousDirectory != directory;

    if (moved && (workspace.isTemporary(previousDirectory) || followsRenamedPatch)) {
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

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager, "External edit: " + ruleName(ruleId));

    traversalRuleState.setRuleSource(ruleId, found.source, edit);

    writtenRules[found.path] = { ruleId, found.source, TextOrigin::Outside };

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::addFoundRule(const WorkspaceFiles::FoundRule& found)
{
    const juce::String name    = directory.getChildFile(found.path).getFileNameWithoutExtension();
    const juce::String message = "added " + found.path + " from the workspace";

    int folderId = rootFolderId;
    int ruleId   = TraversalInfo::noActiveRuleId;

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager, "External edit: " + name);

    folderId = paths.folderForPath(found.path);
    ruleId   = RuleProperties(traversalRuleState.addRule(folderId, edit)).id;

    traversalRuleState.setRuleName(ruleId, name, edit);
    traversalRuleState.setRuleSource(ruleId, found.source, edit);

    writtenRules[found.path] = { ruleId, found.source, TextOrigin::Outside };

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::renameFoundRule(const WorkspaceFiles::FoundRule& found, const juce::String& lostPath, int ruleId)
{
    const juce::String name    = directory.getChildFile(found.path).getFileNameWithoutExtension();
    const juce::String message = "moved " + lostPath + " to " + found.path + " in the workspace";

    const RuleProperties properties(traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId));

    const int currentFolderId = properties.folderId;

    const TextOrigin origin = writtenRules[lostPath].origin;

    int folderId = rootFolderId;

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager, "External edit: move " + ruleName(ruleId));

    folderId = paths.folderForPath(found.path);

    if (folderId != currentFolderId) {
        traversalRuleState.moveRule(ruleId, folderId, std::nullopt, edit);
    }

    traversalRuleState.setRuleName(ruleId, name, edit);

    writtenRules.erase(lostPath);

    writtenRules[found.path] = { ruleId, found.source, origin };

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

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager, "External edit: remove " + ruleName(ruleId));

    traversalRuleState.removeRule(ruleId, edit);

    writtenRules.erase(path);

    if (onExternalChange != nullptr) {
        onExternalChange(message);
    }
}

void ProjectWorkspaceSync::keepOutsideMarks(const WrittenRules& previousRules)
{
    for (const auto& [path, previous] : previousRules) {
        const auto rewritten = writtenRules.find(path);

        const bool hadOutsideText = previous.origin == TextOrigin::Outside;
        const bool holdsSameText  = rewritten != writtenRules.end() && rewritten->second.source == previous.source;

        if (hadOutsideText && holdsSameText) {
            rewritten->second.origin = TextOrigin::Outside;

            writePending = true;
            lastChangeMs = juce::Time::getMillisecondCounter();
        }
    }
}

bool ProjectWorkspaceSync::project()
{
    const juce::String openFailedMessage = "Could not open the rules folder.";

    const WrittenRules previousRules = writtenRules;

    if (directory != juce::File()) {
        const juce::File preferredDirectory = workspace.preferredPath(patch);
        const juce::File preferredRules     = preferredDirectory.getChildFile(WorkspacePaths::rulesFolderName);

        if (preferredDirectory.isSymbolicLink() || preferredRules.isSymbolicLink() || preferredRules.createDirectory().failed()) {
            if (onExternalChange != nullptr) {
                onExternalChange(openFailedMessage);
            }

            return false;
        }
    }

    workspace.acquire(patch);

    writtenRules.clear();
    missingPaths.clear();
    files.readCache.clear();

    const juce::File rulesFolder = directory.getChildFile(WorkspacePaths::rulesFolderName);

    if (directory.isSymbolicLink() || rulesFolder.isSymbolicLink() || rulesFolder.createDirectory().failed()) {
        if (onExternalChange != nullptr) {
            onExternalChange(openFailedMessage);
        }

        return false;
    }

    writtenRules = manifest.read();

    writeRules();

    keepOutsideMarks(previousRules);

    return ! writeFailed;
}

juce::String ProjectWorkspaceSync::ruleName(int ruleId) const
{
    const juce::ValueTree rule = traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    const RuleProperties properties(rule);

    return properties.ruleName;
}
