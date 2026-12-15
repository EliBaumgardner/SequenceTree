#include <catch2/catch_test_macros.hpp>

#include "Processor/Document/Rules/ProjectWorkspaceSync.h"
#include "Processor/Document/PluginDocument.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Support/TemporaryFolder.h"

#include <memory>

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
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ruleState.ensureDefaultRule();

    PatchProperties(patch).patchName.setValue("Song", nullptr);

    const int folderId = ruleState.addFolder(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = ruleState.addRule(folderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    ruleState.setFolderName(folderId, "Bass", nullptr);
    ruleState.setRuleName(ruleId, "Walk", nullptr);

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
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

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
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    const juce::String changedSource = "local Walk = {} function Walk.main(self) advance(3) end return Walk";

    int externalChanges = 0;

    ruleState.ensureDefaultRule();

    workspace.onExternalChange = [&externalChanges](const juce::String&) { ++externalChanges; };

    workspace.open();

    ruleState.setRuleSource(ruleState.activeRuleId, changedSource, nullptr);

    workspace.writeRules();
    workspace.readRules();

    const juce::File ruleFile = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    CHECK(ruleFile.loadFileAsString() == changedSource);
    CHECK(externalChanges == 0);
    CHECK_FALSE(undoManager.canUndo());
}

TEST_CASE("a new rule file adds a rule in folders made to match, and deleting the file removes the rule", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    const juce::String fillSource = "local Fill = {} function Fill.main(self) advance(1) end return Fill";

    ruleState.ensureDefaultRule();

    workspace.open();

    const juce::File fillFile = workspace.directory.getChildFile("rules/Drums/Fill.luau");

    fillFile.create();
    fillFile.replaceWithText(fillSource);

    workspace.readRules();

    const juce::ValueTree fill = ruleNamed(ruleState, "Fill");

    REQUIRE(fill.isValid());

    const int fillId   = fill.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int folderId = ruleState.folderOfRule(fillId);

    const FolderProperties folder(ruleState.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId));

    CHECK(RuleProperties(fill).ruleSource.get() == fillSource);
    CHECK(folder.folderName.get() == "Drums");
    CHECK(ruleState.rules.getNumChildren() == 2);

    fillFile.deleteFile();

    workspace.readRules();

    CHECK_FALSE(ruleNamed(ruleState, "Fill").isValid());
    CHECK(ruleState.rules.getNumChildren() == 1);
}

TEST_CASE("deleting the last rule's file keeps the rule and writes its file again", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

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
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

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

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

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
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    PatchProperties properties(patch);

    ruleState.ensureDefaultRule();

    songFile.create();

    properties.patchName.setValue("Song", nullptr);

    workspace.open();

    const juce::File unsavedDirectory = workspace.directory;

    CHECK(unsavedDirectory.getParentDirectory() == temporary.folder.getChildFile("Workspaces"));
    CHECK(unsavedDirectory.getFileName().startsWith("Song-"));

    properties.patchFile.setValue(songFile.getFullPathName(), nullptr);

    CHECK(workspace.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId)).existsAsFile());
    CHECK_FALSE(unsavedDirectory.exists());
}

TEST_CASE("a saved patch keeps its workspace beside the patch file, and saving it elsewhere moves the workspace", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    const juce::File songFile  = temporary.folder.getChildFile("Song.st");
    const juce::File otherFile = temporary.folder.getChildFile("Other.st");

    PatchProperties properties(patch);

    int moves = 0;

    ruleState.ensureDefaultRule();

    songFile.create();
    otherFile.create();

    properties.patchName.setValue("Song", nullptr);
    properties.patchFile.setValue(songFile.getFullPathName(), nullptr);

    workspace.onDirectoryChanged = [&moves] { ++moves; };

    workspace.open();

    CHECK(workspace.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(moves == 0);

    properties.patchFile.setValue(otherFile.getFullPathName(), nullptr);

    const juce::File movedRule = workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId));

    CHECK(moves == 1);
    CHECK(workspace.directory == temporary.folder.getChildFile("Other.st.workspace"));
    CHECK(movedRule.loadFileAsString() == ruleState.activeRuleSource());
}

TEST_CASE("a new document's untitled workspace stays under the configured music folder", "[workspace]")
{
    const juce::File musicFolder = PluginDocument::musicFolder;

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
    TraversalRuleState rules;

    juce::UndoManager undo;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { rules, undo, patch, temporary.folder };

    rules.ensureDefaultRule();

    const int folderId = rules.addFolder(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = rules.addRule(folderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    rules.setFolderName(folderId, "..", nullptr);
    rules.setRuleName(ruleId, "Walk", nullptr);

    workspace.open();
    workspace.readRules();

    CHECK(workspace.directory.getChildFile("rules/Untitled/Walk.luau").existsAsFile());
    CHECK_FALSE(workspace.directory.getChildFile("Walk.luau").exists());
    CHECK(ruleNamed(rules, "Walk").isValid());
}

TEST_CASE("a missing rules folder is written out again rather than emptying the patch", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ruleState.ensureDefaultRule();

    ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr);
    ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    workspace.directory.getChildFile("rules").deleteRecursively();

    workspace.readRules();

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(workspace.directory.getChildFile(workspace.relativePathOf(ruleState.activeRuleId)).existsAsFile());
}

TEST_CASE("a rule file that cannot be written is not read back as a deleted or added rule", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ruleState.ensureDefaultRule();

    const int walkId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    ruleState.setRuleName(walkId, "Walk", nullptr);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    const juce::File rulesFolder = workspace.directory.getChildFile("rules");

    rulesFolder.setReadOnly(true, false);

    ruleState.setRuleName(walkId, "Run", nullptr);

    workspace.writeRules();
    workspace.readRules();

    rulesFolder.setReadOnly(false, false);

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(ruleNamed(ruleState, "Run").isValid());
    CHECK_FALSE(ruleNamed(ruleState, "Walk").isValid());
}

TEST_CASE("two rules whose names differ only in case keep a file each", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ruleState.ensureDefaultRule();

    const int upperId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int lowerId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    ruleState.setRuleName(upperId, "Walk", nullptr);
    ruleState.setRuleName(lowerId, "walk", nullptr);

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

TEST_CASE("renaming a rule's file renames the rule and keeps its id", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ruleState.ensureDefaultRule();

    const int walkId = ruleState.addRule(ProjectWorkspaceSync::rootFolderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    ruleState.setRuleName(walkId, "Walk", nullptr);
    ruleState.setRuleSource(walkId, "return {}\n", nullptr);

    const int ruleCount = ruleState.rules.getNumChildren();

    workspace.open();

    const juce::File walkFile = workspace.directory.getChildFile(workspace.relativePathOf(walkId));
    const juce::File runFile  = walkFile.getSiblingFile("Run.luau");

    REQUIRE(walkFile.moveFileTo(runFile));

    workspace.readRules();

    const RuleProperties renamed(ruleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, walkId));

    CHECK(ruleState.rules.getNumChildren() == ruleCount);
    CHECK(renamed.ruleName.get() == "Run");
}

TEST_CASE("a second instance of a saved patch gets a workspace of its own", "[workspace]")
{
    TraversalRuleState firstRules;
    TraversalRuleState secondRules;

    juce::UndoManager firstUndo;
    juce::UndoManager secondUndo;

    juce::ValueTree firstPatch  { ValueTreeIdentifiers::Patch };
    juce::ValueTree secondPatch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync first  { firstRules, firstUndo, firstPatch, temporary.folder };
    ProjectWorkspaceSync second { secondRules, secondUndo, secondPatch, temporary.folder };

    const juce::File songFile = temporary.folder.getChildFile("Song.st");

    songFile.create();

    firstRules.ensureDefaultRule();
    secondRules.ensureDefaultRule();

    PatchProperties(firstPatch).patchName.setValue("Song", nullptr);
    PatchProperties(firstPatch).patchFile.setValue(songFile.getFullPathName(), nullptr);
    PatchProperties(secondPatch).patchName.setValue("Song", nullptr);
    PatchProperties(secondPatch).patchFile.setValue(songFile.getFullPathName(), nullptr);

    first.open();
    second.open();

    CHECK(first.directory == temporary.folder.getChildFile("Song.st.workspace"));
    CHECK(second.directory != first.directory);
    CHECK(second.directory.getParentDirectory() == temporary.folder.getChildFile("Workspaces"));
}

TEST_CASE("saving an untitled patch to the file it already names moves its workspace beside it", "[workspace]")
{
    TraversalRuleState ruleState;

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    const juce::File untitledFile = temporary.folder.getChildFile("Untitled.st");

    ruleState.ensureDefaultRule();

    PatchProperties(patch).patchName.setValue("Untitled", nullptr);
    PatchProperties(patch).patchFile.setValue(untitledFile.getFullPathName(), nullptr);

    workspace.open();

    const juce::File unsavedDirectory = workspace.directory;

    untitledFile.create();

    workspace.relocate();

    CHECK(workspace.directory == temporary.folder.getChildFile("Untitled.st.workspace"));
    CHECK_FALSE(unsavedDirectory.exists());
}
