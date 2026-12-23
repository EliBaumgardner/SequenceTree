export module SequenceTree.Processor:WorkspaceDirectory;

import "Libraries/JuceProcessor.h";
import std;

/*
    WorkspaceDirectory chooses where ProjectWorkspaceSync keeps a patch's traversal rule files.
    A saved patch normally has a workspace beside it. Unsaved patches and other instances
    editing the same patch get their own folders under Workspaces.

    acquire checks the folders claimed within this process and tries to lock the chosen path
    across processes. It updates the synchronizer's directory when the claim changes.

    When the patch leaves a temporary folder, the synchronizer deletes the files it wrote there.
    WorkspaceDirectory::moveRemaining then carries the user's own files along without replacing any
    file at the new place, and WorkspaceDirectory::removeEmptyFolders deletes a folder only when
    nothing is left in it.

    ProjectWorkspaceSync owns the WorkspaceDirectory and calls it on the message thread.
*/

class WorkspaceDirectory
{
public:

    WorkspaceDirectory(juce::File& directory, const juce::File& userFolder);
    ~WorkspaceDirectory();

    void acquire(const juce::ValueTree& patch);

    bool isTemporary(const juce::File& folder) const;

    juce::File preferredPath(const juce::ValueTree& patch) const;

    static void moveRemaining     (const juce::File& from, const juce::File& to);
    static void removeEmptyFolders(const juce::File& folder);

private:

    void updateClaim(const juce::File& chosen);

    struct Claims
    {
        juce::StringArray directories;

        juce::CriticalSection lock;
    };

    static inline Claims claims;

    static constexpr const char* finderFileName  = ".DS_Store";
    static constexpr const char* workspacesName  = "Workspaces";
    static constexpr const char* untitledName    = "Untitled";
    static constexpr const char* folderExtension = ".workspace";

    juce::File& directory;

    const juce::File workspaces;

    const juce::String instanceId;

    std::unique_ptr<juce::InterProcessLock> workspaceLock;
};
