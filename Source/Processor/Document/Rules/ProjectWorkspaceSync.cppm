export module SequenceTree.Processor:ProjectWorkspaceSync;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

import :TraversalRuleState;
import :WorkspaceDirectory;
import :WorkspaceFiles;
import :WorkspaceManifest;
import :WorkspacePaths;

/*
    ProjectWorkspaceSync keeps the patch's traversal rules and the script files in its workspace
    in sync. It imports changes saved in an external editor as separate undo steps, waiting until
    a canvas drag finishes so undoing a script change cannot also move a node. A rule is removed
    only after two scans without its file, because an editor that rewrites a file takes it away
    for a moment and removing the rule would change which rule plays. Text from outside stays
    marked until the patch is saved with it: a patch reopened without it reads the file in again.
*/

export class ProjectWorkspaceSync : private juce::ValueTree::Listener,
                             private juce::Timer
{
public:

    enum class ReadTiming;

    ProjectWorkspaceSync(TraversalRuleState& ruleState, juce::UndoManager& undo, juce::ValueTree patchTree, juce::File userFolder);
    ~ProjectWorkspaceSync() override;

    void open                ();
    void relocate            ();
    void beginDocumentReplace();
    void endDocumentReplace  ();
    void writeRules          ();
    void readRules           (ReadTiming timing = ReadTiming::AtOnce);
    void writeReports        (const juce::var& diagnostics, const juce::StringArray& consoleLines);

    juce::String relativePathOf(int ruleId) const;

    std::vector<std::pair<std::string, std::string>> environment() const;

    enum class OtherFiles
    {
        Stay,
        Follow
    };

    enum class ReadTiming
    {
        AtOnce,
        WhenSettled
    };

    static constexpr juce::uint32 writeDelayMs       = 300;
    static constexpr juce::uint32 readIntervalMs     = 500;
    static constexpr juce::uint32 failedWriteRetryMs = 5000;

    static constexpr int tickMs       = 100;
    static constexpr int rootFolderId = WorkspacePaths::rootFolderId;

    std::function<void(const juce::String&)> onExternalChange;
    std::function<void()>                    onDirectoryChanged;

    juce::File directory;

    bool opened = false;

private:

    void valueTreePropertyChanged  (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded       (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved     (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex) override;

    void timerCallback() override;

    void moveToPreferredFolder(OtherFiles otherFiles);

    void compareFoundRules(const std::vector<WorkspaceFiles::FoundRule>& foundRules, WrittenRules& lostRules, std::vector<WorkspaceFiles::FoundRule>& newRules);
    void matchNewRules    (const std::vector<WorkspaceFiles::FoundRule>& newRules, WrittenRules& lostRules);

    void applyEdit       (const WorkspaceFiles::FoundRule& found, const WrittenRule& written);
    void addFoundRule    (const WorkspaceFiles::FoundRule& found);
    void renameFoundRule (const WorkspaceFiles::FoundRule& found, const juce::String& lostPath, int ruleId);
    void removeLostRule  (const juce::String& path, int ruleId);
    void keepOutsideMarks(const WrittenRules& previousRules);

    bool project();

    juce::String ruleName(int ruleId) const;

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    juce::ValueTree patch;

    WorkspaceDirectory workspace;
    WorkspacePaths     paths;
    WorkspaceFiles     files;
    WorkspaceManifest  manifest;

    WrittenRules writtenRules;

    std::set<juce::String> missingPaths;

    juce::uint32 lastChangeMs = 0;
    juce::uint32 lastReadMs   = 0;

    bool writePending      = false;
    bool writeFailed       = false;
    bool replacingDocument = false;

    JuceKit::TreeWatcher rulesWatcher   { *this, traversalRuleState.rules };
    JuceKit::TreeWatcher foldersWatcher { *this, traversalRuleState.folders };
    JuceKit::TreeWatcher patchWatcher   { *this, patch };
};
