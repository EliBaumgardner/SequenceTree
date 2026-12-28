import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

struct SyncedWorkspace
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };
};

static juce::ValueTree ruleNamed(const TraversalRuleState& ruleState, const juce::String& name)
{
    for (const juce::ValueTree& rule : ruleState.rules) {
        const RuleProperties properties(rule);

        if (properties.ruleName.get() == name) {
            return rule;
        }
    }

    return {};
}

TEST_CASE("opening a workspace writes every rule under rules/ in its folders, with a manifest and a guide", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    const int folderId = ruleState.addFolder(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = ruleState.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setFolderName(folderId, "Bass", JuceKit::Edit::untracked);
    ruleState.setRuleName(ruleId, "Walk", JuceKit::Edit::untracked);

    CHECK_FALSE(temporary.folder.getChildFile("Workspaces").exists());

    workspace.open();

    const juce::File directory    = workspace.directory;
    const juce::File walkFile     = directory.getChildFile("rules/Bass/Walk.luau");
    const juce::File manifestFile = directory.getChildFile("manifest.json");
    const juce::File guideFile    = directory.getChildFile("CLAUDE.md");

    const RuleProperties walk(ruleNamed(ruleState, "Walk"));

    const juce::var manifest = juce::JSON::parse(manifestFile.loadFileAsString());

    const int activeRuleId = ruleState.activeRuleId;

    CHECK(directory.getParentDirectory() == temporary.folder.getChildFile("Workspaces"));
    CHECK(directory.getFileName().startsWith("Song-"));
    CHECK(walkFile.loadFileAsString() == walk.ruleSource.get());
    CHECK(directory.getChildFile(workspace.relativePathOf(activeRuleId)).existsAsFile());
    CHECK(manifest["rules"].size() == 2);
    CHECK(manifest["activeRuleFile"].toString() == workspace.relativePathOf(activeRuleId));
    CHECK_FALSE(guideFile.loadFileAsString().contains("Song"));
    CHECK(manifest["patch"].toString() == "Song");
    CHECK(guideFile.loadFileAsString().contains("print(value, ...)"));
}

TEST_CASE("an edit saved to a rule's file changes the rule as one step the user can undo and redo", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    juce::StringArray messages;

    ruleState.ensureDefaultRule();

    const int          ruleId         = ruleState.activeRuleId;
    const juce::String originalSource = ruleState.activeRuleSource();

    workspace.onExternalChange = [&messages](const juce::String& message) { messages.add(message); };

    workspace.open();

    const juce::String rulePath = workspace.relativePathOf(ruleId);

    workspace.directory.getChildFile(rulePath).replaceWithText(editedSource);
    workspace.readRules();

    CHECK(ruleState.activeRuleSource() == editedSource);
    CHECK(messages.size() == 1);
    CHECK(messages[0].contains(rulePath));

    undoManager.undo();

    CHECK(ruleState.activeRuleSource() == originalSource);

    undoManager.redo();

    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("the workspace's own writes are never read back as edits", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String changedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    int externalChanges = 0;

    ruleState.ensureDefaultRule();

    workspace.onExternalChange = [&externalChanges](const juce::String&) { ++externalChanges; };

    workspace.open();

    ruleState.setRuleSource(ruleState.activeRuleId, changedSource, JuceKit::Edit::untracked);

    workspace.writeRules();
    workspace.readRules();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    CHECK(ruleFile.loadFileAsString() == changedSource);
    CHECK(externalChanges == 0);
    CHECK_FALSE(undoManager.canUndo());
}

TEST_CASE("a new rule file adds a rule in folders made to match, and deleting the file removes the rule", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String fillSource = "local Fill = {} function Fill.main(self) advance(1) end return Fill";

    ruleState.ensureDefaultRule();

    workspace.open();

    const juce::File fillFile = workspace.directory.getChildFile("rules/Drums/Fill.luau");

    fillFile.create();
    fillFile.replaceWithText(fillSource);

    workspace.readRules();

    const juce::ValueTree fill = ruleNamed(ruleState, "Fill");

    REQUIRE(fill.isValid());

    const int fillId   = fill.getProperty(JuceKit::CanvasIdentifiers::Id);
    const int folderId = ruleState.folderOfRule(fillId);

    const FolderProperties folder(ruleState.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId));

    CHECK(RuleProperties(fill).ruleSource.get() == fillSource);
    CHECK(folder.folderName.get() == "Drums");
    CHECK(ruleState.rules.getNumChildren() == 2);

    fillFile.deleteFile();

    workspace.readRules();
    workspace.readRules();

    CHECK_FALSE(ruleNamed(ruleState, "Fill").isValid());
    CHECK(ruleState.rules.getNumChildren() == 1);
}

TEST_CASE("deleting the last rule's file keeps the rule and writes its file again", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    workspace.open();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    ruleFile.deleteFile();

    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == 1);

    workspace.writeRules();

    CHECK(ruleFile.loadFileAsString() == ruleState.activeRuleSource());
}

TEST_CASE("the drawer's problems and Console lines are written under .sequencetree", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::var diagnostics = juce::JSON::parse("{ \"compileErrors\": [] }");

    const juce::StringArray consoleLines { "[run 1] pitch 60", "[build] 'Default' is playing" };

    ruleState.ensureDefaultRule();

    workspace.writeReports(diagnostics, consoleLines);

    CHECK_FALSE(temporary.folder.getChildFile("Workspaces").exists());

    workspace.open();
    workspace.writeReports(diagnostics, consoleLines);

    const juce::File reports = workspace.directory.getChildFile(".sequencetree");

    const juce::var written = juce::JSON::parse(reports.getChildFile("diagnostics.json").loadFileAsString());

    CHECK(written["compileErrors"].isArray());
    CHECK(reports.getChildFile("console.log").loadFileAsString() == consoleLines.joinIntoString("\n"));
}

TEST_CASE("an untitled patch's workspace is a folder of its own instance, removed when the instance closes", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    std::unique_ptr<ProjectWorkspaceSync> first  = std::make_unique<ProjectWorkspaceSync>(ruleState, undoManager, patch, temporary.folder);
    std::unique_ptr<ProjectWorkspaceSync> second = std::make_unique<ProjectWorkspaceSync>(ruleState, undoManager, patch, temporary.folder);

    const juce::File workspaces = temporary.folder.getChildFile("Workspaces");

    ruleState.ensureDefaultRule();

    first->open();
    second->open();

    const juce::File firstDirectory = first->directory;

    CHECK(firstDirectory.getParentDirectory() == workspaces);
    CHECK(firstDirectory.getFileName().startsWith("Untitled-"));
    CHECK(firstDirectory != second->directory);
    CHECK(firstDirectory.isDirectory());

    first.reset();

    CHECK_FALSE(firstDirectory.exists());
    CHECK(second->directory.isDirectory());
}

TEST_CASE("saving an unsaved patch moves its workspace beside the patch file and removes the one in the user folder", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    workspace.open();

    const juce::File unsavedDirectory = workspace.directory;

    CHECK(unsavedDirectory.getParentDirectory() == temporary.folder.getChildFile("Workspaces"));
    CHECK(unsavedDirectory.getFileName().startsWith("Song-"));

    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    CHECK(workspace.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId)).existsAsFile());
    CHECK_FALSE(unsavedDirectory.exists());
}

TEST_CASE("a saved patch keeps its workspace beside the patch file, and saving it elsewhere moves the workspace", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile  = temporary.folder.getChildFile("Song.st");
    const juce::File otherFile = temporary.folder.getChildFile("Other.st");

    int moves = 0;

    ruleState.ensureDefaultRule();

    songFile.create();
    otherFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    workspace.onDirectoryChanged = [&moves] { ++moves; };

    workspace.open();

    CHECK(workspace.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(moves == 0);

    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, otherFile.getFullPathName(), nullptr);

    const juce::File movedRule = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    CHECK(moves == 1);
    CHECK(workspace.directory == temporary.folder.getChildFile("Other.st.workspace"));
    CHECK(movedRule.loadFileAsString() == ruleState.activeRuleSource());
}

TEST_CASE("opening another patch never applies the old workspace's unread edits to it", "[workspace]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File songFile  = temporary.folder.getChildFile("Song.sqtree");
    const juce::File otherFile = temporary.folder.getChildFile("Other.sqtree");

    const juce::String otherSource  = "local Run = {} function Run.main(self) advance(1) end return Run";
    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";
    const juce::String extraSource  = "local Extra = {} function Extra.main(self) advance(2) end return Extra";

    PluginDocument document;

    juce::ValueTree otherState;

    int otherRuleCount = 0;

    songFile.create();
    otherFile.create();

    {
        PluginDocument other;

        const int runId = other.traversalRuleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

        other.traversalRuleState.setRuleName(runId, "Run", JuceKit::Edit::untracked);
        other.traversalRuleState.setRuleSource(runId, otherSource, JuceKit::Edit::untracked);

        other.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Other", nullptr);
        other.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, otherFile.getFullPathName(), nullptr);

        otherState     = other.createState(juce::ValueTree { "Parameters" });
        otherRuleCount = other.traversalRuleState.rules.getNumChildren();
    }

    const int walkId = document.traversalRuleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    document.traversalRuleState.setRuleName(walkId, "Walk", JuceKit::Edit::untracked);

    document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    document.workspaceSync.open();

    const juce::File songWorkspace = document.workspaceSync.directory;
    const juce::File walkFile      = songWorkspace.getChildFile(document.workspaceSync.relativePathOf(walkId));

    REQUIRE(walkFile.replaceWithText(editedSource));
    REQUIRE(walkFile.getSiblingFile("Extra.luau").replaceWithText(extraSource));

    document.restore(otherState);

    const RuleProperties run(ruleNamed(document.traversalRuleState, "Run"));

    CHECK(document.traversalRuleState.rules.getNumChildren() == otherRuleCount);
    CHECK(run.ruleSource.get() == otherSource);
    CHECK_FALSE(ruleNamed(document.traversalRuleState, "Extra").isValid());
    CHECK(document.workspaceSync.directory != songWorkspace);
}

TEST_CASE("the user's own files in an untitled workspace move with a renamed patch and stay when the patch closes", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    std::unique_ptr<ProjectWorkspaceSync> workspace = std::make_unique<ProjectWorkspaceSync>(ruleState, undoManager, patch, temporary.folder);

    ruleState.ensureDefaultRule();

    workspace->open();

    const juce::File untitledDirectory = workspace->directory;

    REQUIRE(untitledDirectory.getChildFile("notes.txt").replaceWithText("mine"));
    REQUIRE(untitledDirectory.getChildFile("rules/drafts/idea.txt").create().wasOk());

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    const juce::File renamedDirectory = workspace->directory;

    CHECK(renamedDirectory != untitledDirectory);
    CHECK(renamedDirectory.getChildFile("notes.txt").loadFileAsString() == "mine");
    CHECK(renamedDirectory.getChildFile("rules/drafts/idea.txt").existsAsFile());
    CHECK_FALSE(untitledDirectory.exists());

    workspace.reset();

    CHECK(renamedDirectory.getChildFile("notes.txt").loadFileAsString() == "mine");
    CHECK_FALSE(renamedDirectory.getChildFile("manifest.json").exists());
}

TEST_CASE("an edit the workspace has not read yet is part of a saved state, and its file outlives the patch", "[workspace]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    const int settleMs = static_cast<int>(ProjectWorkspaceSync::writeDelayMs) + ProjectWorkspaceSync::tickMs;

    juce::MemoryBlock savedState;

    juce::File ruleFile;

    {
        SequenceTreeAudioProcessor processor;

        ProjectWorkspaceSync& workspace = processor.document.workspaceSync;

        workspace.open();

        ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(processor.document.traversalRuleState.activeRuleId));

        REQUIRE(ruleFile.replaceWithText(editedSource));

        juce::Thread::sleep(settleMs);

        processor.getStateInformation(savedState);

        CHECK(processor.document.traversalRuleState.activeRuleSource() == editedSource);
        CHECK(savedState.toString().contains("advance(3)"));

        REQUIRE(ruleFile.replaceWithText(editedSource + " "));
    }

    CHECK(ruleFile.loadFileAsString() == editedSource + " ");

    ruleFile.getParentDirectory().getParentDirectory().deleteRecursively();
}

TEST_CASE("saving during a mouse drag or while a rule file is being written leaves the edit for a later read", "[workspace]")
{
    SequenceTreeAudioProcessor processor;

    ProjectWorkspaceSync& workspace = processor.document.workspaceSync;
    TraversalRuleState&   ruleState = processor.document.traversalRuleState;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    const juce::ModifierKeys modifiersBefore = juce::ModifierKeys::currentModifiers;

    const int settleMs = static_cast<int>(ProjectWorkspaceSync::writeDelayMs) + ProjectWorkspaceSync::tickMs;

    juce::MemoryBlock savedState;

    workspace.open();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    REQUIRE(ruleFile.replaceWithText(editedSource));

    processor.getStateInformation(savedState);

    CHECK(ruleState.activeRuleSource() != editedSource);

    juce::Thread::sleep(settleMs);

    juce::ModifierKeys::currentModifiers = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);

    processor.getStateInformation(savedState);

    juce::ModifierKeys::currentModifiers = modifiersBefore;

    CHECK(ruleState.activeRuleSource() != editedSource);

    processor.getStateInformation(savedState);

    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("restoring a state into the same workspace never applies the old patch's unread edit to the new rules", "[workspace]")
{
    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.sqtree");

    const juce::String savedSource  = "local Walk = {} function Walk.main(self) advance(1) end return Walk";
    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    PluginDocument document;

    songFile.create();

    document.patchFiles.patchFolder = temporary.folder;

    const int ruleId = document.traversalRuleState.activeRuleId;

    document.traversalRuleState.setRuleSource(ruleId, savedSource, JuceKit::Edit::untracked);

    document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    const juce::ValueTree savedState = document.createState(juce::ValueTree { "Parameters" });

    document.workspaceSync.open();

    const juce::File directory = document.workspaceSync.directory;
    const juce::File ruleFile  = directory.getChildFile(document.workspaceSync.relativePathOf(ruleId));

    const juce::Time editTime = juce::Time::getCurrentTime();

    REQUIRE(ruleFile.replaceWithText(editedSource));
    REQUIRE(ruleFile.setLastModificationTime(editTime));

    document.restore(savedState);

    REQUIRE(ruleFile.setLastModificationTime(editTime));

    document.workspaceSync.readRules();

    CHECK(document.workspaceSync.directory == directory);
    CHECK(document.traversalRuleState.activeRuleSource() == savedSource);
    CHECK(ruleFile.loadFileAsString() == savedSource);
}

TEST_CASE("a new rule file in a folder whose name differs only in case joins the folder the disk says it is", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [rules, undo, patch, temporary, workspace] = synced;

    rules.ensureDefaultRule();

    const int folderId = rules.addFolder(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = rules.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    rules.setFolderName(folderId, "Bass", JuceKit::Edit::untracked);
    rules.setRuleName(ruleId, "Walk", JuceKit::Edit::untracked);

    workspace.open();

    rules.setFolderName(folderId, "bass", JuceKit::Edit::untracked);

    workspace.writeRules();

    const juce::File writtenFolder = workspace.directory.getChildFile("rules/Bass");
    const juce::File renamedFolder = workspace.directory.getChildFile("rules/bass");

    const bool sameFolderOnDisk = writtenFolder.getFileIdentifier() == renamedFolder.getFileIdentifier();

    REQUIRE(writtenFolder.getChildFile("Fill.luau").replaceWithText("local Fill = {} function Fill.main(self) advance(1) end return Fill"));

    workspace.readRules();

    const int fillId = ruleNamed(rules, "Fill").getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK((rules.folderOfRule(fillId) == folderId) == sameFolderOnDisk);
    CHECK((rules.folders.getNumChildren() == 1) == sameFolderOnDisk);
}

TEST_CASE("a rule file saved during a mouse drag is read after the drag, so the drag stays one undo step", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    const juce::ModifierKeys modifiersBefore = juce::ModifierKeys::currentModifiers;

    const int waitMs = static_cast<int>(ProjectWorkspaceSync::writeDelayMs + ProjectWorkspaceSync::readIntervalMs) + 3 * ProjectWorkspaceSync::tickMs;

    ruleState.ensureDefaultRule();

    workspace.open();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    juce::ModifierKeys::currentModifiers = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);

    REQUIRE(ruleFile.replaceWithText(editedSource));

    juce::Thread::sleep(waitMs);

    juce::Timer::callPendingTimersSynchronously();

    CHECK(ruleState.activeRuleSource() != editedSource);

    juce::ModifierKeys::currentModifiers = modifiersBefore;

    juce::Thread::sleep(waitMs);

    juce::Timer::callPendingTimersSynchronously();

    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("a new document's untitled workspace stays under the configured music folder", "[workspace]")
{
    const juce::File musicFolder = JuceKit::PatchFiles::musicFolder;

    std::unique_ptr<PluginDocument> document = std::make_unique<PluginDocument>();

    document->workspaceSync.open();

    const juce::File directory = document->workspaceSync.directory;

    CHECK(directory.isAChildOf(musicFolder));
    CHECK(directory.isDirectory());

    document.reset();

    CHECK_FALSE(directory.exists());
}

TEST_CASE("dot folders stay below rules and survive a workspace scan", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [rules, undo, patch, temporary, workspace] = synced;

    rules.ensureDefaultRule();

    const int folderId = rules.addFolder(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = rules.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    rules.setFolderName(folderId, "..", JuceKit::Edit::untracked);
    rules.setRuleName(ruleId, "Walk", JuceKit::Edit::untracked);

    workspace.open();
    workspace.readRules();

    CHECK(workspace.directory.getChildFile("rules/Untitled/Walk.luau").existsAsFile());
    CHECK_FALSE(workspace.directory.getChildFile("Walk.luau").exists());
    CHECK(ruleNamed(rules, "Walk").isValid());
}

TEST_CASE("a new rule file in the folder written for a dot folder joins that folder instead of making another", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [rules, undo, patch, temporary, workspace] = synced;

    const juce::String fillSource = "local Fill = {} function Fill.main(self) advance(1) end return Fill";

    rules.ensureDefaultRule();

    const int folderId = rules.addFolder(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = rules.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    rules.setFolderName(folderId, "..", JuceKit::Edit::untracked);
    rules.setRuleName(ruleId, "Walk", JuceKit::Edit::untracked);

    workspace.open();

    const int folderCount = rules.folders.getNumChildren();

    const juce::File fillFile = workspace.directory.getChildFile("rules/Untitled/Fill.luau");

    fillFile.create();
    fillFile.replaceWithText(fillSource);

    workspace.readRules();

    const juce::ValueTree fill = ruleNamed(rules, "Fill");

    REQUIRE(fill.isValid());

    const int fillId = fill.getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK(rules.folderOfRule(fillId) == folderId);
    CHECK(rules.folders.getNumChildren() == folderCount);
}

TEST_CASE("a missing rules folder is written out again rather than emptying the patch", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked);
    ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    workspace.directory.getChildFile("rules").deleteRecursively();

    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId)).existsAsFile());
}

TEST_CASE("a rule file that cannot be written is not read back as a deleted or added rule", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    const int walkId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(walkId, "Walk", JuceKit::Edit::untracked);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    const juce::File rulesFolder = workspace.directory.getChildFile("rules");

    rulesFolder.setReadOnly(true, false);

    ruleState.setRuleName(walkId, "Run", JuceKit::Edit::untracked);

    workspace.writeRules();
    workspace.readRules();

    rulesFolder.setReadOnly(false, false);

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(ruleNamed(ruleState, "Run").isValid());
    CHECK_FALSE(ruleNamed(ruleState, "Walk").isValid());
}

TEST_CASE("a rule file that cannot be written fails at once and does not stop external edits coming in", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    const juce::uint32 fastWriteMs    = 250;
    const juce::uint32 readDeadlineMs = 5000;
    const int          pollIntervalMs = 50;

    ruleState.ensureDefaultRule();

    const int folderId = ruleState.addFolder(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(ValueTreeIdentifiers::FolderId);
    const int walkId   = ruleState.addRule(folderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setFolderName(folderId, "Bass", JuceKit::Edit::untracked);
    ruleState.setRuleName(walkId, "Walk", JuceKit::Edit::untracked);

    workspace.open();

    const juce::File bassFolder = workspace.directory.getChildFile(workspace.relativePathOf(walkId)).getParentDirectory();
    const juce::File activeFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    REQUIRE(bassFolder.setReadOnly(true, false));

    ruleState.setRuleSource(walkId, "return {}\n", JuceKit::Edit::untracked);

    const juce::uint32 writeStartMs = juce::Time::getMillisecondCounter();

    workspace.writeRules();

    const juce::uint32 writeMs = juce::Time::getMillisecondCounter() - writeStartMs;

    REQUIRE(activeFile.replaceWithText(editedSource));

    const juce::uint32 deadlineMs = juce::Time::getMillisecondCounter() + readDeadlineMs;

    while (ruleState.activeRuleSource() != editedSource && juce::Time::getMillisecondCounter() < deadlineMs) {
        juce::Thread::sleep(pollIntervalMs);

        juce::Timer::callPendingTimersSynchronously();
    }

    bassFolder.setReadOnly(false, false);

    CHECK(writeMs < fastWriteMs);
    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("two rules whose names differ only in case keep a file each", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    const int upperId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int lowerId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(upperId, "Walk", JuceKit::Edit::untracked);
    ruleState.setRuleName(lowerId, "walk", JuceKit::Edit::untracked);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();
    workspace.readRules();

    const juce::String upperPath = workspace.relativePathOf(upperId);
    const juce::String lowerPath = workspace.relativePathOf(lowerId);

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK_FALSE(upperPath.equalsIgnoreCase(lowerPath));
    CHECK(workspace.directory.getChildFile(upperPath).existsAsFile());
    CHECK(workspace.directory.getChildFile(lowerPath).existsAsFile());
}

TEST_CASE("renaming a rule by letter case alone keeps its file and the rule", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    const int kickId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(kickId, "kick", JuceKit::Edit::untracked);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    ruleState.setRuleName(kickId, "Kick", JuceKit::Edit::untracked);

    workspace.writeRules();
    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(ruleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, kickId).isValid());
    CHECK(workspace.directory.getChildFile(workspace.relativePathOf(kickId)).existsAsFile());
}

TEST_CASE("renaming a rule's file renames the rule and keeps its id", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    const int walkId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(walkId, "Walk", JuceKit::Edit::untracked);
    ruleState.setRuleSource(walkId, "return {}\n", JuceKit::Edit::untracked);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    const juce::File walkFile = workspace.directory.getChildFile(workspace.relativePathOf(walkId));
    const juce::File runFile  = walkFile.getSiblingFile("Run.luau");

    REQUIRE(walkFile.moveFileTo(runFile));

    workspace.readRules();

    const RuleProperties renamed(ruleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, walkId));

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(renamed.ruleName.get() == "Run");
}

TEST_CASE("a second instance of a saved patch gets a workspace of its own", "[workspace]")
{
    TraversalRuleState firstRules;
    TraversalRuleState secondRules;

    juce::UndoManager firstUndo;
    juce::UndoManager secondUndo;

    juce::ValueTree firstPatch  { JuceKit::PatchIdentifiers::Patch };
    juce::ValueTree secondPatch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    ProjectWorkspaceSync first  { firstRules, firstUndo, firstPatch, temporary.folder };
    ProjectWorkspaceSync second { secondRules, secondUndo, secondPatch, temporary.folder };

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    songFile.create();

    firstRules.ensureDefaultRule();
    secondRules.ensureDefaultRule();

    firstPatch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    firstPatch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);
    secondPatch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    secondPatch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    first.open();
    second.open();

    CHECK(first.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(second.directory != first.directory);
    CHECK(second.directory.getParentDirectory() == temporary.folder.getChildFile("Workspaces"));
}

TEST_CASE("saving an untitled patch to the file it already names moves its workspace beside it", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File untitledFile = temporary.folder.getChildFile("Untitled.st");

    ruleState.ensureDefaultRule();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Untitled", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, untitledFile.getFullPathName(), nullptr);

    workspace.open();

    const juce::File unsavedDirectory = workspace.directory;

    untitledFile.create();

    workspace.relocate();

    CHECK(workspace.directory == temporary.folder.getChildFile("Untitled.st.workspace"));
    CHECK_FALSE(unsavedDirectory.exists());
}

TEST_CASE("a rule file edited while the patch was closed is read in when the workspace opens again", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    juce::File ruleFile;

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        ruleFile = closed.directory.getChildFile(closed.relativePathOf(ruleState.activeRuleId));
    }

    ruleFile.replaceWithText(editedSource);

    ProjectWorkspaceSync reopened { ruleState, undoManager, patch, temporary.folder };

    reopened.open();
    reopened.readRules();

    CHECK(ruleFile.loadFileAsString() == editedSource);
    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("a rule file added while the patch was closed becomes a rule when the workspace opens again", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String addedSource = "local Extra = {} function Extra.main(self) advance(1) end return Extra";

    juce::File addedFile;

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        addedFile = closed.directory.getChildFile("rules/Extra.luau");
    }

    addedFile.replaceWithText(addedSource);

    ProjectWorkspaceSync reopened { ruleState, undoManager, patch, temporary.folder };

    reopened.open();
    reopened.readRules();

    const RuleProperties extra(ruleNamed(ruleState, "Extra"));

    CHECK(addedFile.existsAsFile());
    CHECK(extra.ruleSource.get() == addedSource);
}

TEST_CASE("rule files the workspace wrote itself follow the patch when the patch changed while closed", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String changedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    juce::File ruleFile;
    juce::File extraFile;

    int extraId = -1;

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    extraId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(extraId, "Extra", JuceKit::Edit::untracked);

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        ruleFile  = closed.directory.getChildFile(closed.relativePathOf(ruleState.activeRuleId));
        extraFile = closed.directory.getChildFile(closed.relativePathOf(extraId));
    }

    ruleState.setRuleSource(ruleState.activeRuleId, changedSource, JuceKit::Edit::untracked);
    ruleState.removeRule(extraId, JuceKit::Edit::untracked);

    ProjectWorkspaceSync reopened { ruleState, undoManager, patch, temporary.folder };

    reopened.open();
    reopened.readRules();

    CHECK(ruleFile.loadFileAsString() == changedSource);
    CHECK(ruleState.activeRuleSource() == changedSource);
    CHECK_FALSE(extraFile.exists());
    CHECK_FALSE(ruleNamed(ruleState, "Extra").isValid());
}

TEST_CASE("an edit saved to a rule's file while the rule also changes in SequenceTree is kept and comes in as a step to undo", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String appSource  = "local Walk = {} function Walk.main(self) advance(2) end return Walk";
    const juce::String diskSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    juce::File ruleFile;

    ruleState.ensureDefaultRule();

    workspace.open();

    ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    undoManager.beginNewTransaction();

    ruleState.setRuleSource(ruleState.activeRuleId, appSource, JuceKit::Edit::join(undoManager));

    ruleFile.replaceWithText(diskSource);

    workspace.writeRules();

    CHECK(ruleFile.loadFileAsString() == diskSource);

    workspace.readRules();

    CHECK(ruleState.activeRuleSource() == diskSource);

    undoManager.undo();

    CHECK(ruleState.activeRuleSource() == appSource);
}

TEST_CASE("an edit saved in an untitled workspace just before the patch is saved moves with the workspace", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    workspace.open();

    workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId)).replaceWithText(editedSource);

    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    const juce::File movedRule = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    CHECK(workspace.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(ruleState.activeRuleSource() == editedSource);
    CHECK(movedRule.loadFileAsString() == editedSource);
}

TEST_CASE("a workspace that cannot move beside the saved patch keeps the untitled one", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile    = temporary.folder.getChildFile("Song.st");
    const juce::File besideRules = temporary.folder.getChildFile("Song.st.workspace").getChildFile("rules");
    const juce::File elsewhere   = temporary.folder.getChildFile("Elsewhere");

    ruleState.ensureDefaultRule();

    songFile.create();
    elsewhere.createDirectory();
    besideRules.getParentDirectory().createDirectory();

    elsewhere.createSymbolicLink(besideRules, true);

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    workspace.open();

    const juce::File unsavedRule = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    CHECK(unsavedRule.existsAsFile());
}

TEST_CASE("a rule whose file is missing for one scan keeps its id and stays live when the file returns, and goes after a second scan without it", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    const int walkId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, JuceKit::Edit::untracked).getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.setRuleName(walkId, "Walk", JuceKit::Edit::untracked);
    ruleState.setRuleSource(walkId, "return {}\n", JuceKit::Edit::untracked);

    ruleState.activeRuleId.setValue(walkId, JuceKit::Edit::untracked);

    workspace.open();

    const juce::String walkPath = workspace.relativePathOf(walkId);

    const juce::File walkFile = workspace.directory.getChildFile(walkPath);

    const juce::String walkText = walkFile.loadFileAsString();

    REQUIRE(walkFile.deleteFile());

    workspace.readRules();

    const int liveWhileMissing = ruleState.activeRuleId;

    REQUIRE(walkFile.replaceWithText(walkText));

    workspace.readRules();

    CHECK(liveWhileMissing == walkId);
    CHECK(ruleState.activeRuleId.get() == walkId);
    CHECK(workspace.relativePathOf(walkId) == walkPath);
    CHECK(ruleState.rules.getNumChildren() == 2);

    REQUIRE(walkFile.deleteFile());

    workspace.readRules();
    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == 1);
}

TEST_CASE("a workspace that cannot be made beside the saved patch stays where it is and still reads edits made there", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");
    const juce::File inTheWay = temporary.folder.getChildFile("Song.st.workspace");

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    ruleState.ensureDefaultRule();

    songFile.create();

    REQUIRE(inTheWay.replaceWithText("not a folder"));

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);

    workspace.open();

    const juce::File untitledDirectory = workspace.directory;
    const juce::File ruleFile          = untitledDirectory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    REQUIRE(ruleFile.replaceWithText(editedSource));

    workspace.readRules();

    CHECK(workspace.directory == untitledDirectory);
    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("renaming a saved patch's file takes its workspace folder along with the user's own files", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");
    const juce::File tuneFile = temporary.folder.getChildFile("Tune.st");

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    workspace.open();

    const juce::File songWorkspace = workspace.directory;

    REQUIRE(songWorkspace.getChildFile("notes.txt").replaceWithText("mine"));
    REQUIRE(songFile.moveFileTo(tuneFile));

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Tune", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, tuneFile.getFullPathName(), nullptr);

    CHECK(workspace.directory == temporary.folder.getChildFile("Tune.st.workspace"));
    CHECK(workspace.directory.getChildFile("notes.txt").loadFileAsString() == "mine");
    CHECK_FALSE(songWorkspace.exists());
}

TEST_CASE("a hidden file beside the rule files is not read as a rule", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    ruleState.ensureDefaultRule();

    workspace.open();

    const juce::File ruleFile   = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));
    const juce::File hiddenFile = ruleFile.getSiblingFile(".#" + ruleFile.getFileName());

    REQUIRE(hiddenFile.replaceWithText("return {}\n"));

    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == 1);
}

TEST_CASE("renaming a rule whose file holds an edit not yet read keeps one rule, which takes the edit", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    ruleState.ensureDefaultRule();

    const int ruleId = ruleState.activeRuleId;

    workspace.open();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleId));

    REQUIRE(ruleFile.replaceWithText(editedSource));

    ruleState.setRuleName(ruleId, "Renamed", JuceKit::Edit::untracked);

    workspace.writeRules();
    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == 1);
    CHECK(ruleState.activeRuleSource() == editedSource);
}

TEST_CASE("an outside edit that was read in and left unsaved wins again when the patch is reopened, with the saved text one undo away", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    juce::File ruleFile;

    ruleState.ensureDefaultRule();

    const int          ruleId      = ruleState.activeRuleId;
    const juce::String savedSource = ruleState.activeRuleSource();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        ruleFile = closed.directory.getChildFile(closed.relativePathOf(ruleId));

        REQUIRE(ruleFile.replaceWithText(editedSource));

        closed.readRules();
        closed.writeRules();
    }

    ruleState.setRuleSource(ruleId, savedSource, JuceKit::Edit::untracked);

    undoManager.clearUndoHistory();

    ProjectWorkspaceSync reopened { ruleState, undoManager, patch, temporary.folder };

    reopened.open();
    reopened.readRules();

    const juce::String reopenedSource = ruleState.activeRuleSource();

    undoManager.undo();

    CHECK(ruleFile.loadFileAsString() == editedSource);
    CHECK(reopenedSource == editedSource);
    CHECK(ruleState.activeRuleSource() == savedSource);
}

TEST_CASE("a rule file added outside and left unsaved is still on disk, and a rule again, when the patch is reopened", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    const juce::String fillSource = "local Fill = {} function Fill.main(self) advance(1) end return Fill";

    juce::File fillFile;

    ruleState.ensureDefaultRule();

    songFile.create();

    patch.setProperty(JuceKit::PatchIdentifiers::PatchName, "Song", nullptr);
    patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, songFile.getFullPathName(), nullptr);

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        fillFile = closed.directory.getChildFile("rules/Fill.luau");

        REQUIRE(fillFile.replaceWithText(fillSource));

        closed.readRules();
        closed.writeRules();
    }

    const int fillId = ruleNamed(ruleState, "Fill").getProperty(JuceKit::CanvasIdentifiers::Id);

    ruleState.removeRule(fillId, JuceKit::Edit::untracked);

    ProjectWorkspaceSync reopened { ruleState, undoManager, patch, temporary.folder };

    reopened.open();
    reopened.readRules();

    CHECK(fillFile.loadFileAsString() == fillSource);
    CHECK(RuleProperties(ruleNamed(ruleState, "Fill")).ruleSource.get() == fillSource);
}

TEST_CASE("restoring the patch over an outside edit keeps that text under .sequencetree/replaced and says where", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    juce::StringArray messages;

    ruleState.ensureDefaultRule();

    const int          ruleId      = ruleState.activeRuleId;
    const juce::String savedSource = ruleState.activeRuleSource();

    workspace.onExternalChange = [&messages](const juce::String& message) { messages.add(message); };

    workspace.open();

    const juce::String rulePath = workspace.relativePathOf(ruleId);
    const juce::String keptPath = ".sequencetree/replaced/" + rulePath;

    const juce::File ruleFile = workspace.directory.getChildFile(rulePath);
    const juce::File keptFile = workspace.directory.getChildFile(keptPath);

    REQUIRE(ruleFile.replaceWithText(editedSource));

    workspace.readRules();
    workspace.beginDocumentReplace();

    ruleState.setRuleSource(ruleId, savedSource, JuceKit::Edit::untracked);

    workspace.endDocumentReplace();

    CHECK(ruleFile.loadFileAsString() == savedSource);
    CHECK(keptFile.loadFileAsString() == editedSource);
    CHECK(messages[messages.size() - 1].contains(keptPath));
}

TEST_CASE("an untitled patch that closes leaves a rule file edited outside on disk", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { JuceKit::PatchIdentifiers::Patch };

    JuceKit::TemporaryFolder temporary;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";

    juce::File ruleFile;

    ruleState.ensureDefaultRule();

    {
        ProjectWorkspaceSync closed { ruleState, undoManager, patch, temporary.folder };

        closed.open();

        ruleFile = closed.directory.getChildFile(closed.relativePathOf(ruleState.activeRuleId));

        REQUIRE(ruleFile.replaceWithText(editedSource));

        closed.readRules();
    }

    CHECK(ruleFile.loadFileAsString() == editedSource);
}

TEST_CASE("once a save holds an outside edit, replacing its file keeps no copy", "[workspace]")
{
    SyncedWorkspace synced;

    auto& [ruleState, undoManager, patch, temporary, workspace] = synced;

    const juce::String editedSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";
    const juce::String typedSource  = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    ruleState.ensureDefaultRule();

    const int ruleId = ruleState.activeRuleId;

    workspace.open();

    const juce::File ruleFile   = workspace.directory.getChildFile(workspace.relativePathOf(ruleId));
    const juce::File keptFolder = workspace.directory.getChildFile(".sequencetree/replaced");

    REQUIRE(ruleFile.replaceWithText(editedSource));

    workspace.readRules();

    patch.setProperty(JuceKit::PatchIdentifiers::FileVersion, "the version a save wrote", nullptr);

    ruleState.setRuleSource(ruleId, typedSource, JuceKit::Edit::untracked);

    workspace.writeRules();

    CHECK(ruleFile.loadFileAsString() == typedSource);
    CHECK_FALSE(keptFolder.exists());
}
