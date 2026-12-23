module SequenceTree.Processor;

WorkspaceDirectory::WorkspaceDirectory(juce::File& current, const juce::File& userFolder)
    : directory (current),
      workspaces(userFolder.getChildFile(workspacesName)),
      instanceId(juce::Uuid().toString())
{
}

WorkspaceDirectory::~WorkspaceDirectory()
{
    if (directory == juce::File()) {
        return;
    }

    updateClaim({});

    if (workspaceLock != nullptr) {
        workspaceLock->exit();
    }
}

void WorkspaceDirectory::acquire(const juce::ValueTree& patch)
{
    juce::File chosen = preferredPath(patch);

    if (chosen != directory) {
        const auto pathHash = chosen.getFullPathName().hashCode64();

        const juce::String lockName = "SequenceTree-" + juce::String::toHexString(pathHash);

        auto lock = std::make_unique<juce::InterProcessLock>(lockName);

        if (chosen.isSymbolicLink() || !lock->enter(0)) {
            chosen = workspaces.getChildFile(instanceId);

            lock.reset();
        }

        if (workspaceLock != nullptr) {
            workspaceLock->exit();
        }

        workspaceLock = std::move(lock);
    }

    updateClaim(chosen);
}

bool WorkspaceDirectory::isTemporary(const juce::File& folder) const
{
    return folder.isAChildOf(workspaces) && ! folder.isSymbolicLink();
}

juce::File WorkspaceDirectory::preferredPath(const juce::ValueTree& patch) const
{
    const PatchProperties properties(patch);

    const juce::String patchPath  = properties.patchFile;
    const juce::String besidePath = patchPath + folderExtension;

    const juce::String patchName = properties.patchName;

    juce::String folderStem = juce::File::createLegalFileName(patchName);

    if (folderStem.isEmpty()) {
        folderStem = untitledName;
    }

    const juce::String instanceFolderName = folderStem + "-" + instanceId;

    const juce::File instanceDirectory = workspaces.getChildFile(instanceFolderName);

    if (!juce::File::isAbsolutePath(patchPath) || !juce::File(patchPath).existsAsFile()) {
        return instanceDirectory;
    }

    const juce::File besidePatch(besidePath);

    const juce::ScopedLock lock(claims.lock);

    if (besidePatch != directory && claims.directories.contains(besidePatch.getFullPathName())) {
        return instanceDirectory;
    }

    return besidePatch;
}

void WorkspaceDirectory::moveRemaining(const juce::File& from, const juce::File& to)
{
    for (const juce::File& child : from.findChildFiles(juce::File::findFilesAndDirectories, false, "*", juce::File::FollowSymlinks::no)) {
        const juce::File target = to.getChildFile(child.getFileName());

        const bool bothFolders = child.isDirectory() && target.isDirectory() && ! child.isSymbolicLink() && ! target.isSymbolicLink();

        if (bothFolders) {
            moveRemaining(child, target);
        }
        else if (! target.exists() && ! target.isSymbolicLink()) {
            child.moveFileTo(target);
        }
    }
}

void WorkspaceDirectory::removeEmptyFolders(const juce::File& folder)
{
    folder.getChildFile(finderFileName).deleteFile();

    for (const juce::File& child : folder.findChildFiles(juce::File::findDirectories, false, "*", juce::File::FollowSymlinks::no)) {
        if (! child.isSymbolicLink()) {
            removeEmptyFolders(child);
        }
    }

    folder.deleteFile();
}

void WorkspaceDirectory::updateClaim(const juce::File& chosen)
{
    const juce::String releasedPath = directory.getFullPathName();
    const juce::String claimedPath  = chosen.getFullPathName();

    const juce::ScopedLock lock(claims.lock);

    claims.directories.removeString(releasedPath);

    if (chosen != juce::File()) {
        claims.directories.add(claimedPath);
    }

    directory = chosen;
}
