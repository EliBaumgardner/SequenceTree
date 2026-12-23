export module SequenceTree.Processor:ProjectWorkspaceSync;

import "Libraries/JuceProcessor.h";
import std;

import :TraversalRuleState;
import :WorkspaceDirectory;
import :WorkspaceFiles;
import :WorkspaceManifest;
import :WorkspacePaths;

/*
    ProjectWorkspaceSync lets the user edit a patch's traversal rules as .luau files. When the
    rules window first opens a terminal, ProjectWorkspaceSync::open creates a working folder for
    the patch. WorkspaceDirectory selects and claims that folder for this instance, WorkspaceFiles
    reads and writes the files in it, WorkspaceManifest keeps the record of what was written, and
    WorkspacePaths matches file and folder names with the patch's rules. ProjectWorkspaceSync
    decides when each of them runs and turns what they find into document edits.

    ProjectWorkspaceSync::writeRules copies changes from TraversalRuleState to disk.
    ProjectWorkspaceSync::readRules applies external edits to the document as undoable changes. If
    the entire rules folder disappears, the synchronizer recreates the files from the patch so the
    rules survive.

    ProjectWorkspaceSync::relocate reads the folder before moving it, so an edit saved just
    before the patch is saved elsewhere moves with it, and so do files SequenceTree did not write.
    Opening another patch or restoring a state replaces the rules instead: PluginDocument::restore
    brackets that with ProjectWorkspaceSync::beginDocumentReplace, which reads the last edits into
    the patch being replaced, and ProjectWorkspaceSync::endDocumentReplace, which writes the new
    patch's rules. The old workspace's files therefore never reach the new patch.

    A temporary folder that is no longer needed loses only what the synchronizer wrote. It stays
    when it still holds a file of the user's own or an edit that was never read.

    The timer and SequenceTreeAudioProcessor::getStateInformation call readRules with
    ReadTiming::WhenSettled. It then leaves the folder alone while a mouse button is down, because
    reading an edit starts an undo step and would split the drag in two. It also applies nothing
    until every rule file has been unchanged for writeDelayMs, because another program may still
    be writing one. The timer reads the edit later, and a state saved before that does not hold it.

    A rule file that cannot be written is tried again every failedWriteRetryMs, and the folder is
    still read in the meantime, so one unwritable file never stops external edits coming in.

    The synchronizer never overwrites or deletes a rule file whose text it did not write. The
    manifest records a hash of each text it wrote, so a file edited or added while the patch was
    closed is read in when the workspace opens, and an edit saved while the same rule changes in
    SequenceTree is kept on disk and read in as a step the user can undo.

    PluginDocument owns the ProjectWorkspaceSync, whose timer and file work run on the message
    thread.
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

    void applyEdit      (const WorkspaceFiles::FoundRule& found, const WrittenRule& written);
    void addFoundRule   (const WorkspaceFiles::FoundRule& found);
    void renameFoundRule(const WorkspaceFiles::FoundRule& found, const juce::String& lostPath, int ruleId);
    void removeLostRule (const juce::String& path, int ruleId);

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

    juce::uint32 lastChangeMs = 0;
    juce::uint32 lastReadMs   = 0;

    bool writePending      = false;
    bool writeFailed       = false;
    bool replacingDocument = false;
};
