import "Libraries/JuceInterface.h";
import "Libraries/System.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

static const char* const printingRule = "local Walk = {}\n"
                                        "function Walk.main(self)\n"
                                        "    print('pitch', 60)\n"
                                        "end\n"
                                        "return Walk\n";

static BridgeCommands::ConsoleCommand printedLine(AudioUIBridge& bridge, std::string_view text, std::uint64_t generation, std::uint64_t sequence)
{
    const int runId      = 3;
    const int textLength = static_cast<int>(text.size());

    const NodeInfo::Id nodeId { 1 };

    BridgeCommands::ConsoleCommand command { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Line, generation, runId, 0, nodeId };

    command.textStart  = bridge.consoleText.write(text).value();
    command.textLength = textLength;
    command.sequence   = sequence;

    return command;
}

TEST_CASE("a compile fills the rules drawer's Errors pane and counts its errors on the tab", "[editor][rules][bottompanel]")
{
    KitUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const int ruleId      = 2;
    const int panelWidth  = 600;
    const int panelHeight = KitUI::BottomDrawer::barHeight;

    const std::vector<ScriptDiagnostic> twoErrors { { "first", 1, 1, 1 }, { "second", 2, 1, 1 } };
    const std::vector<ScriptDiagnostic> noErrors;

    panel.setLookAndFeel(&lookAndFeel);
    panel.setSize(panelWidth, panelHeight);

    panel.showCompileResult(ruleId, "Default", twoErrors);

    CHECK(panel.errorLogPane.rowList.rows.size() == 2);
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 2);
    CHECK(panel.drawer.getBounds() == panel.getLocalBounds());

    panel.showCompileResult(ruleId, "Default", noErrors);

    CHECK(panel.errorLogPane.rowList.rows.empty());
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 0);

    panel.setLookAndFeel(nullptr);
}

TEST_CASE("clicking the rules drawer's status line opens the Errors pane for a problem and the Console otherwise", "[editor][rules][bottompanel]")
{
    KitUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const int panelWidth  = 600;
    const int panelHeight = KitUI::BottomDrawer::barHeight;

    panel.setLookAndFeel(&lookAndFeel);
    panel.setSize(panelWidth, panelHeight);

    REQUIRE(panel.drawer.onStatusClicked != nullptr);

    panel.showStatus("1 error", KitUI::BottomDrawer::StatusTone::Error);
    panel.drawer.onStatusClicked();

    CHECK(panel.drawer.state == KitUI::BottomDrawer::State::Expanded);
    CHECK(panel.drawer.activeTab == RulesBottomPanel::errorsTab);
    CHECK(panel.errorLogPane.isVisible());

    panel.showStatus("compiled to 120 bytes - live", KitUI::BottomDrawer::StatusTone::Success);
    panel.drawer.onStatusClicked();

    CHECK(panel.drawer.activeTab == RulesBottomPanel::consoleTab);
    CHECK(panel.consolePane.isVisible());

    panel.setLookAndFeel(nullptr);
}

TEST_CASE("what the playing script prints reaches the Console as one line, its text read from the bridge's ring", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(activeRule.publishActiveTraversalRule().succeeded());

    const std::uint64_t generation = snapshots.getPublished()->traversalScript->generation;

    REQUIRE_FALSE(panel.consolePane.log.entries.empty());

    CHECK(panel.consolePane.log.entries.back().text.contains("is playing"));
    CHECK(panel.debugSession.liveGeneration == generation);

    bridge.console.push(printedLine(bridge, "pitch 60", generation, 0));

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().text == "pitch 60");
    CHECK(panel.consolePane.log.entries.back().category == "run 3");
    CHECK(panel.drawer.tabs[RulesBottomPanel::consoleTab].hasActivity);
}

TEST_CASE("a fault of the playing script is traced to its function and line, counted once, and cleared by the next publish", "[editor][rules][bottompanel][errorlog]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(activeRule.publishActiveTraversalRule().succeeded());

    const ScriptProgram& script = *snapshots.getPublished()->traversalScript;

    const int printLine = 3;

    BridgeCommands::RuntimeFaultCommand command;

    command.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    command.fault.scriptGeneration = script.generation;
    command.fault.frames[0].line   = printLine;
    command.fault.frameCount       = 1;

    std::ranges::copy(std::string_view("main"), command.fault.frames[0].function.begin());

    const std::size_t consoleLinesBefore = panel.consolePane.log.entries.size();

    bridge.faults.push(command);
    bridge.faults.push(command);

    panel.drainBridge();

    REQUIRE(panel.errorLogPane.faults.size() == 1);
    REQUIRE(panel.errorLogPane.rowList.rows.size() == 2);

    CHECK(panel.errorLogPane.faults.front().repeatCount == 2);
    CHECK(panel.errorLogPane.rowList.rows[1].text == "at main()");
    CHECK(panel.errorLogPane.locations[1].line == printLine);
    CHECK(panel.errorLogPane.locations[1].ruleId == ruleState.activeRuleId);
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 1);
    CHECK(panel.drawer.statusText == "1 runtime fault");
    CHECK(panel.consolePane.log.entries.size() == consoleLinesBefore + 1);
    CHECK(panel.consolePane.log.entries.back().actionId == 0);

    ruleState.setRuleSource(ruleState.activeRuleId, juce::String(printingRule) + "\n", nullptr);

    REQUIRE(activeRule.publishActiveTraversalRule().succeeded());

    CHECK(panel.errorLogPane.faults.empty());
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 0);
}

TEST_CASE("showing the Terminal tab starts the shell in the workspace, and the shell outlives the drawer", "[editor][rules][bottompanel][terminal]")
{
    KitUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    std::unique_ptr<RulesBottomPanel> panel = std::make_unique<RulesBottomPanel>(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const int panelWidth  = 600;
    const int panelHeight = 300;

    ruleState.ensureDefaultRule();

    panel->setLookAndFeel(&lookAndFeel);
    panel->setSize(panelWidth, panelHeight);
    panel->drawer.showTab(RulesBottomPanel::terminalTab);

    const int childId = terminalSession.pty.childId;

    CHECK(panel->drawer.activeTab == RulesBottomPanel::terminalTab);
    CHECK(terminalSession.status == KitUI::TerminalSession::Status::Running);
    CHECK(workspace.opened);

    panel->setLookAndFeel(nullptr);
    panel.reset();

    CHECK(kill(childId, 0) == 0);
    CHECK(terminalSession.onStatusChanged == nullptr);
    CHECK(terminalSession.onScreenChanged == nullptr);

    terminalSession.stop();

    CHECK(kill(childId, 0) == -1);
    CHECK(terminalSession.status == KitUI::TerminalSession::Status::Ended);
}

TEST_CASE("opening the rules drawer does not report drops that happened before it opened", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    bridge.console.overflowed.store(true);
    bridge.faults.overflowed.store(true);
    bridge.consoleNotesDropped.store(true);
    bridge.consoleEventsDeferred.store(true);

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    panel.drainBridge();

    for (const KitUI::LogConsoleView::Entry& entry : panel.consolePane.log.entries) {
        CHECK(entry.severity != KitUI::LogConsoleView::Severity::Warning);
    }
}

TEST_CASE("the rules drawer reports a full fault queue", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    bool reported = false;

    bridge.faults.overflowed.store(true);

    panel.drainBridge();

    for (const KitUI::LogConsoleView::Entry& entry : panel.consolePane.log.entries) {
        if (entry.category == "fault" && entry.severity == KitUI::LogConsoleView::Severity::Warning) {
            reported = true;
        }
    }

    CHECK(reported);
}

TEST_CASE("a fault from a script that has since been replaced is not shown", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const std::uint64_t replacedGeneration = 4;
    const std::uint64_t liveGeneration     = 5;

    BridgeCommands::RuntimeFaultCommand staleFault;

    staleFault.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    staleFault.fault.scriptGeneration = replacedGeneration;
    staleFault.fault.frameCount       = 1;

    panel.debugSession.liveGeneration = liveGeneration;

    bridge.faults.push(staleFault);

    panel.drainBridge();

    CHECK(panel.errorLogPane.faults.empty());
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 0);
}

TEST_CASE("the drawer writes the current problems and the Console's lines into an opened workspace", "[editor][rules][bottompanel][workspace]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const std::vector<ScriptDiagnostic> twoErrorsAndAWarning { { "first", 1, 1, 1 }, { "second", 2, 3, 1 }, { "unused", 3, 1, 1, ScriptDiagnostic::Severity::Warning } };

    ruleState.ensureDefaultRule();

    workspace.open();

    panel.showCompileResult(ruleState.activeRuleId, "Default", twoErrorsAndAWarning);

    panel.consolePane.addReport({ KitUI::LogConsoleView::Severity::Info, "build", "hello" });

    panel.exportReports();

    const juce::File reports = workspace.directory.getChildFile(".sequencetree");

    const juce::var diagnostics = juce::JSON::parse(reports.getChildFile("diagnostics.json").loadFileAsString());

    REQUIRE(diagnostics["compileErrors"].size() == 2);
    REQUIRE(diagnostics["compileWarnings"].size() == 1);

    const juce::var secondError = diagnostics["compileErrors"][1];
    const juce::var warning     = diagnostics["compileWarnings"][0];

    CHECK(secondError["file"].toString() == workspace.relativePathOf(ruleState.activeRuleId));
    CHECK(static_cast<int>(secondError["line"]) == 2);
    CHECK(static_cast<int>(secondError["column"]) == 3);
    CHECK(secondError["message"].toString() == "second");
    CHECK(warning["message"].toString() == "unused");
    CHECK(reports.getChildFile("console.log").loadFileAsString().contains("[build] hello"));
}

TEST_CASE("the Console shows prints and faults in the order the audio thread sent them", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    BridgeCommands::RuntimeFaultCommand fault;

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(activeRule.publishActiveTraversalRule().succeeded());

    const ScriptProgram& script = *snapshots.getPublished()->traversalScript;

    fault.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    fault.fault.scriptGeneration = script.generation;
    fault.fault.frames[0].line   = 3;
    fault.fault.frameCount       = 1;
    fault.sequence               = 1;

    bridge.console.push(printedLine(bridge, "60", script.generation, 2));
    bridge.faults.push(fault);

    panel.drainBridge();

    const std::size_t entryCount = panel.consolePane.log.entries.size();

    REQUIRE(entryCount >= 2);

    CHECK(panel.consolePane.log.entries[entryCount - 2].category == "fault");
    CHECK(panel.consolePane.log.entries.back().text == "60");
}

TEST_CASE("the Console notes playback starting and stopping, and notes playback dropped or played late", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    playing.store(true);

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().category == "playback");
    CHECK(panel.consolePane.log.entries.back().text == "started");

    bridge.consoleNotesDropped.store(true);

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().text.contains("too many notes"));
    CHECK_FALSE(bridge.consoleNotesDropped.load());

    bridge.consoleEventsDeferred.store(true);

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().text.contains("fell behind"));

    playing.store(false);

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().text == "stopped");
}

TEST_CASE("a rule that stops compiling is noted in the Console once for each change in its error count", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    const std::vector<ScriptDiagnostic> twoErrors { { "first", 1, 1, 1 }, { "second", 2, 3, 1 } };
    const std::vector<ScriptDiagnostic> noErrors;

    panel.showCompileResult(2, "Walk", twoErrors);

    const std::size_t entriesAfterFailure = panel.consolePane.log.entries.size();

    CHECK(panel.consolePane.log.entries.back().category == "build");
    CHECK(panel.consolePane.log.entries.back().text == "'Walk' does not compile (errors: 2)");

    panel.showCompileResult(2, "Walk", twoErrors);
    panel.showCompileResult(2, "Walk", noErrors);

    CHECK(panel.consolePane.log.entries.size() == entriesAfterFailure);
}

TEST_CASE("a print from a script that no walk is stepping is labelled script in the Console", "[editor][rules][bottompanel][console]")
{
    const int pitch = 60;

    ScriptConsolePane consolePane;

    const BridgeCommands::ConsoleCommand line { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Line, 0, std::nullopt, 0, NodeInfo::Id { 1 } };

    consolePane.addCommand(line, juce::String(pitch));

    REQUIRE_FALSE(consolePane.log.entries.empty());

    CHECK(consolePane.log.entries.back().text == "60");
    CHECK(consolePane.log.entries.back().category == "script");
}

TEST_CASE("a line the full text ring refuses is reported as dropped, not as left out by the call", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    BridgeWriter writer { bridge };

    ScriptReporter reporter { writer };

    const std::size_t lineBytes = 256;
    const std::size_t lineCount = ConsoleTextRing::capacity / lineBytes;

    const std::string fullLine(lineBytes, 'x');

    const ScriptConsoleEvent longLine { ScriptPrintKind::Line, 0, fullLine };
    const ScriptConsoleEvent refused  { ScriptPrintKind::Line, 0, "refused" };

    for (std::size_t index = 0; index < lineCount; ++index) {
        reporter.logConsole(longLine);
    }

    reporter.logConsole(refused);

    panel.drainBridge();

    REQUIRE_FALSE(panel.consolePane.log.entries.empty());

    const KitUI::LogConsoleView::Entry& last = panel.consolePane.log.entries.back();

    CHECK(last.severity == KitUI::LogConsoleView::Severity::Warning);
    CHECK(last.text == "some lines were dropped because the console fell behind");
}

TEST_CASE("the console shows lines again after its queue and its text ring were both full", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher snapshots;

    ActiveRulePublisher activeRule { ruleState, snapshots };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    KitUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, activeRule, bridge, playing, workspace, terminalSession);

    BridgeWriter writer { bridge };

    ScriptReporter reporter { writer };

    const std::size_t lineBytes = 256;
    const std::size_t lineCount = ConsoleTextRing::capacity / lineBytes;

    const std::string fullLine(lineBytes, 'x');

    const ScriptConsoleEvent note     { ScriptPrintKind::Throttled, 0, {} };
    const ScriptConsoleEvent longLine { ScriptPrintKind::Line, 0, fullLine };
    const ScriptConsoleEvent refused  { ScriptPrintKind::Line, 0, "refused" };
    const ScriptConsoleEvent visible  { ScriptPrintKind::Line, 0, "visible" };

    for (int index = 0; index < AudioUIBridge::consoleCapacity; ++index) {
        reporter.logConsole(note);
    }

    for (std::size_t index = 0; index < lineCount; ++index) {
        reporter.logConsole(longLine);
    }

    panel.drainBridge();

    reporter.logConsole(refused);

    panel.drainBridge();

    reporter.logConsole(visible);

    panel.drainBridge();

    REQUIRE_FALSE(panel.consolePane.log.entries.empty());

    CHECK(panel.consolePane.log.entries.back().text == "visible");
}
