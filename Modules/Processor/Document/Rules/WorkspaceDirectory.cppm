export module SequenceTree.Processor:WorkspaceDirectory;

import SequenceTree.Libraries;
import SequenceTree.Standard;

/*
    WorkspaceDirectory chooses where ProjectWorkspaceSync keeps a patch's traversal rule files.
    A saved patch normally has a workspace beside it. Unsaved patches and other instances
    editing the same patch get their own folders under Workspaces.

    acquire checks the folders claimed within this process and tries to lock the chosen path
    across processes. It updates the synchronizer's directory when the claim changes.
    Only temporary folders are removed when the patch moves or the workspace closes.
*/

class WorkspaceDirectory
{
public:

    WorkspaceDirectory(juce::File& directory, const juce::File& userFolder);
    ~WorkspaceDirectory();

    void acquire        (const juce::ValueTree& patch);
    void removeTemporary(const juce::File& previous) const;

    juce::File preferredPath(const juce::ValueTree& patch) const;

private:

    void updateClaim(const juce::File& chosen);

    struct Claims
    {
        juce::StringArray directories;

        juce::CriticalSection lock;
    };

    static inline Claims claims;

    static constexpr const char* workspacesName  = "Workspaces";
    static constexpr const char* untitledName    = "Untitled";
    static constexpr const char* folderExtension = ".workspace";

    juce::File& directory;

    const juce::File workspaces;

    const juce::String instanceId;

    std::unique_ptr<juce::InterProcessLock> workspaceLock;
};
