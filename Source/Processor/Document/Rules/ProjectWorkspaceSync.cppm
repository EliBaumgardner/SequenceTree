export module SequenceTree.Processor:ProjectWorkspaceSync;

import SequenceTree.Libraries;
import std;

import :TraversalRuleState;
import :WorkspaceDirectory;

/*
    ProjectWorkspaceSync lets the user edit a patch's traversal rules as .luau files. When the
    rules window first opens a terminal, ProjectWorkspaceSync::open creates a working folder for
    the patch. WorkspaceDirectory selects and claims that folder for this instance.

    ProjectWorkspaceSync::writeRules copies changes from TraversalRuleState to disk.
    ProjectWorkspaceSync::readRules applies external edits to the document as undoable changes. If
    the entire rules folder disappears, the synchronizer recreates the files from the patch so the
    rules survive.

    On a disk that ignores letter case, a rule renamed by case alone keeps its file under the old
    spelling: ProjectWorkspaceSync::isSameFile matches the two paths by file identity, so the file
    is neither deleted nor read back as a new rule.

    ProjectWorkspaceSync::relocate reads the folder before moving it, so an edit saved just
    before the patch is saved elsewhere moves with it. Opening another patch or restoring a state
    replaces the rules instead: PluginDocument::restore brackets that with
    ProjectWorkspaceSync::beginDocumentReplace and ProjectWorkspaceSync::endDocumentReplace, and
    the workspace then moves to the new patch's folder without reading the old one, so the old
    workspace's files never reach the new patch.

    A rule file that cannot be written is tried again every failedWriteRetryMs, and the folder is
    still read in the meantime, so one unwritable file never stops external edits coming in.

    The synchronizer never overwrites or deletes a rule file whose text it did not write. The
    manifest records a hash of each text it wrote, so a file edited or added while the patch was
    closed is read in when the workspace opens, and an edit saved while the same rule changes in
    SequenceTree is kept on disk and read in as a step the user can undo.
*/

export class ProjectWorkspaceSync : private juce::ValueTree::Listener,
                             private juce::Timer
{
public:

    ProjectWorkspaceSync(TraversalRuleState& ruleState, juce::UndoManager& undo, juce::ValueTree patchTree, juce::File userFolder);
    ~ProjectWorkspaceSync() override;

    void open                ();
    void relocate            ();
    void beginDocumentReplace();
    void endDocumentReplace  ();
    void writeRules          ();
    void readRules           ();
    void writeReports        (const juce::var& diagnostics, const juce::StringArray& consoleLines);

    juce::String relativePathOf(int ruleId) const;

    std::vector<std::pair<std::string, std::string>> environment() const;

    struct WrittenRule
    {
        int ruleId = -1;

        juce::String source;
    };

    enum class FileWrite
    {
        written,
        keptEdit,
        failed
    };

    struct FoundRule
    {
        juce::String path;
        juce::String source;

        juce::Time modified;

        juce::int64 size = 0;
    };

    static constexpr juce::uint32 writeDelayMs       = 300;
    static constexpr juce::uint32 readIntervalMs     = 500;
    static constexpr juce::uint32 failedWriteRetryMs = 5000;

    static constexpr int tickMs       = 100;
    static constexpr int rootFolderId = 0;
    static constexpr int lastPosition = -1;

    static constexpr const char* rulesFolderName   = "rules";
    static constexpr const char* reportsFolderName = ".sequencetree";
    static constexpr const char* ruleExtension     = ".luau";
    static constexpr const char* manifestName      = "manifest.json";
    static constexpr const char* guideName         = "CLAUDE.md";
    static constexpr const char* diagnosticsName   = "diagnostics.json";
    static constexpr const char* consoleName       = "console.log";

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

    void moveToPreferredFolder(const juce::File& previousDirectory);

    bool project      ();
    bool writeManifest() const;
    bool writeGuide   () const;

    bool isRuleFile(const juce::File& file) const;

    void applyEdit        (const FoundRule& found, const WrittenRule& written);
    void compareFoundRules(const std::vector<FoundRule>& foundRules, std::map<juce::String, WrittenRule>& lostRules, std::vector<FoundRule>& newRules);
    void addFoundRule     (const FoundRule& found);
    void renameFoundRule  (const FoundRule& found, const juce::String& lostPath, int ruleId);

    void matchNewRules    (const std::vector<FoundRule>& newRules, std::map<juce::String, WrittenRule>& lostRules);
    void removeLostRule   (const juce::String& path, int ruleId);

    bool writeRuleFiles        (const std::map<juce::String, WrittenRule>& projected, std::map<juce::String, WrittenRule>& recorded) const;
    bool removeUnprojectedFiles(const std::map<juce::String, WrittenRule>& projected, std::map<juce::String, WrittenRule>& recorded) const;

    FileWrite writeRuleFile(const juce::String& path, const juce::String& source, const juce::String& baseline) const;

    std::map<juce::String, WrittenRule> projectRules  () const;
    std::map<juce::String, WrittenRule> recordedWrites() const;

    std::vector<FoundRule> findRules();

    bool isSameFile(const juce::String& path, const juce::File& file) const;

    juce::String writtenPathOf(const juce::File& file) const;

    int folderForPath(const juce::String& path);

    juce::String ruleName(int ruleId) const;

    static juce::String diskNameOf(const juce::String& name);

    TraversalRuleState& traversalRuleState;
    juce::UndoManager&  undoManager;

    juce::ValueTree patch;

    WorkspaceDirectory workspace;

    std::map<juce::String, WrittenRule> writtenRules;
    std::map<juce::String, FoundRule>   readCache;

    juce::uint32 lastChangeMs = 0;
    juce::uint32 lastReadMs   = 0;

    bool writePending      = false;
    bool writeFailed       = false;
    bool replacingDocument = false;
};
