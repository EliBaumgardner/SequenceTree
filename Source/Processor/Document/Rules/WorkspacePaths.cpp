module SequenceTree.Processor;

WorkspacePaths::WorkspacePaths(const juce::File& directory, TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager)
    : directory         (directory),
      traversalRuleState(traversalRuleState),
      undoManager       (undoManager)
{
}

WrittenRules WorkspacePaths::projectRules() const
{
    const juce::String rulesPrefix = juce::String(rulesFolderName) + "/";

    WrittenRules projected;

    juce::StringArray takenPaths;

    for (const juce::ValueTree& rule : traversalRuleState.rules) {
        const RuleProperties properties(rule);

        const int ruleId = rule.getProperty(KitUI::CanvasIdentifiers::Id);

        juce::StringArray segments = traversalRuleState.pathOf(ruleId);

        int markNumber = ruleId;

        for (juce::String& segment : segments) {
            segment = diskNameOf(segment);
        }

        const juce::String pathStem = rulesPrefix + segments.joinIntoString("/");

        juce::String path = pathStem + ruleExtension;

        while (takenPaths.contains(path, true)) {
            path = pathStem + " (" + juce::String(markNumber) + ")" + ruleExtension;
            ++markNumber;
        }

        takenPaths.add(path);

        projected[path] = { ruleId, properties.ruleSource.get() };
    }

    return projected;
}

juce::String WorkspacePaths::writtenPathOf(const juce::File& file, const WrittenRules& written) const
{
    const juce::String diskPath = file.getRelativePathFrom(directory).replaceCharacter('\\', '/');

    const auto holdsFile = [this, &file](const auto& entry) { return isSameFile(directory.getChildFile(entry.first), file); };

    if (written.contains(diskPath)) {
        return diskPath;
    }

    const auto match = std::ranges::find_if(written, holdsFile);

    if (match == written.end()) {
        return diskPath;
    }

    return match->first;
}

int WorkspacePaths::folderForPath(const juce::String& path)
{
    juce::StringArray folderNames = juce::StringArray::fromTokens(path, "/", "");

    const int fileIndex = folderNames.size() - 1;

    int parentId = rootFolderId;

    juce::File parentOnDisk = directory.getChildFile(rulesFolderName);

    folderNames.remove(fileIndex);
    folderNames.remove(0);

    for (const juce::String& folderName : folderNames) {
        const juce::File folderOnDisk = parentOnDisk.getChildFile(diskNameOf(folderName));

        std::optional<int> matchedId = folderShownAs(folderOnDisk, parentId);

        if (! matchedId.has_value()) {
            matchedId = static_cast<int>(traversalRuleState.addFolder(parentId, &undoManager).getProperty(ValueTreeIdentifiers::FolderId));

            traversalRuleState.setFolderName(*matchedId, folderName, &undoManager);
        }

        parentId     = *matchedId;
        parentOnDisk = folderOnDisk;
    }

    return parentId;
}

bool WorkspacePaths::isSameFile(const juce::File& first, const juce::File& second)
{
    const bool sameSpelling = first.getFullPathName() == second.getFullPathName();
    const bool bothExist    = first.exists() && second.exists();

    return sameSpelling || (bothExist && first.getFileIdentifier() == second.getFileIdentifier());
}

juce::String WorkspacePaths::diskNameOf(const juce::String& name)
{
    const juce::String legalName = juce::File::createLegalFileName(name).trim();

    if (legalName.isEmpty() || legalName == "." || legalName == "..") {
        return "Untitled";
    }

    return legalName;
}

std::optional<int> WorkspacePaths::folderShownAs(const juce::File& folderOnDisk, int parentId) const
{
    std::optional<int> matchedId;

    for (const juce::ValueTree& folder : traversalRuleState.folders) {
        const FolderProperties properties(folder);

        const juce::File shownFolder = folderOnDisk.getSiblingFile(diskNameOf(properties.folderName.get()));

        if (properties.parentFolderId == parentId && isSameFile(shownFolder, folderOnDisk)) {
            matchedId = properties.folderId.get();
        }
    }

    return matchedId;
}
