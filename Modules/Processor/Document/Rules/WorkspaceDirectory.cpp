module;

#include <memory>
#include <utility>

module SequenceTree.Processor;

import SequenceTree.Libraries;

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

    removeTemporary(directory);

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

void WorkspaceDirectory::removeTemporary(const juce::File& previous) const
{
    if (previous.isAChildOf(workspaces) && !previous.isSymbolicLink()) {
        previous.deleteRecursively();
    }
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
