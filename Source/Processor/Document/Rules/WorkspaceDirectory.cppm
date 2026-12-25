export module SequenceTree.Processor:WorkspaceDirectory;

import "JuceKit/JuceProcessor.h";
import std;

/*
    WorkspaceDirectory gives each open copy of a patch its own folder for external script editing.
    A saved patch normally uses a folder beside the patch file. If another instance already has
    that folder open, a separate workspace keeps changes to one performance from affecting the
    other.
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
