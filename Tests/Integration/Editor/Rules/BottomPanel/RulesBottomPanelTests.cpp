#include <catch2/catch_test_macros.hpp>

#include "Editor/Rules/BottomPanel/RulesBottomPanel.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

#include "Processor/Document/ValueTreeIdentifiers.h"
#include "Support/TemporaryFolder.h"

#include <cstddef>
#include <memory>
#include <signal.h>

static const char* const printingRule = "class Walk : defaultTraversal {\n"
                                        "public:\n"
                                        "    void main() {\n"
                                        "        print(\"pitch\", 60);\n"
                                        "    }\n"
                                        "};\n";

TEST_CASE("a compile fills the rules drawer's Errors pane and counts its errors on the tab", "[editor][rules][bottompanel]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const int ruleId      = 2;
    const int panelWidth  = 600;
    const int panelHeight = ArsNovaUI::BottomDrawer::barHeight;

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
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const int panelWidth  = 600;
    const int panelHeight = ArsNovaUI::BottomDrawer::barHeight;

    panel.setLookAndFeel(&lookAndFeel);
    panel.setSize(panelWidth, panelHeight);

    REQUIRE(panel.drawer.onStatusClicked != nullptr);

    panel.showStatus("1 error", ArsNovaUI::BottomDrawer::StatusTone::Error);
    panel.drawer.onStatusClicked();

    CHECK(panel.drawer.state == ArsNovaUI::BottomDrawer::State::Expanded);
    CHECK(panel.drawer.activeTab == RulesBottomPanel::errorsTab);
    CHECK(panel.errorLogPane.isVisible());

    panel.showStatus("12 instructions - live", ArsNovaUI::BottomDrawer::StatusTone::Success);
    panel.drawer.onStatusClicked();

    CHECK(panel.drawer.activeTab == RulesBottomPanel::consoleTab);
    CHECK(panel.consolePane.isVisible());

    panel.setLookAndFeel(nullptr);
}

TEST_CASE("what the playing script prints reaches the Console as one line with its text read back", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(publisher.publishActiveTraversalRule().succeeded());

    const std::uint64_t generation = publisher.getPublished()->traversalScript->generation;

    const BridgeCommands::ConsoleCommand text    { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Text, generation, 3, 0, 1, 0 };
    const BridgeCommands::ConsoleCommand number  { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Int, generation, 3, 0, 1, 60 };
    const BridgeCommands::ConsoleCommand lineEnd { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::LineEnd, generation, 3, 0, 1, 0 };

    REQUIRE_FALSE(panel.consolePane.log.entries.empty());

    CHECK(panel.consolePane.log.entries.back().text.contains("is playing"));
    CHECK(panel.debugSession.liveGeneration == generation);

    bridge.console.push(text);
    bridge.console.push(number);
    bridge.console.push(lineEnd);

    panel.drainBridge();

    CHECK(panel.consolePane.log.entries.back().text == "pitch 60");
    CHECK(panel.consolePane.log.entries.back().category == "run 3");
    CHECK(panel.drawer.tabs[RulesBottomPanel::consoleTab].hasActivity);
}

TEST_CASE("a fault of the playing script is traced to its function and line, counted once, and cleared by the next publish", "[editor][rules][bottompanel][errorlog]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(publisher.publishActiveTraversalRule().succeeded());

    const RTScript& script = *publisher.getPublished()->traversalScript;

    const std::size_t mainIndex = static_cast<std::size_t>(script.mainFunction);
    const int         mainEntry = script.functions[mainIndex].entry;
    const std::size_t entryLine = static_cast<std::size_t>(mainEntry);
    const int         mainLine  = script.debugInfo->instructionLines[entryLine];

    BridgeCommands::RuntimeFaultCommand command;

    command.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    command.fault.scriptGeneration = script.generation;
    command.fault.callStack[0]     = mainEntry;
    command.fault.callDepth        = 1;

    const std::size_t consoleLinesBefore = panel.consolePane.log.entries.size();

    bridge.faults.push(command);
    bridge.faults.push(command);

    panel.drainBridge();

    REQUIRE(panel.errorLogPane.faults.size() == 1);
    REQUIRE(panel.errorLogPane.rowList.rows.size() == 2);

    CHECK(panel.errorLogPane.faults.front().repeatCount == 2);
    CHECK(panel.errorLogPane.rowList.rows[1].text == "at main()");
    CHECK(panel.errorLogPane.locations[1].line == mainLine);
    CHECK(panel.errorLogPane.locations[1].ruleId == ruleState.activeRuleId);
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 1);
    CHECK(panel.drawer.statusText == "1 runtime fault");
    CHECK(panel.consolePane.log.entries.size() == consoleLinesBefore + 1);
    CHECK(panel.consolePane.log.entries.back().actionId == 0);

    ruleState.setRuleSource(ruleState.activeRuleId, juce::String(printingRule) + "\n", nullptr);

    REQUIRE(publisher.publishActiveTraversalRule().succeeded());

    CHECK(panel.errorLogPane.faults.empty());
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 0);
}

TEST_CASE("Send to Terminal opens the Terminal, starts the shell in the workspace with the problems typed in, and the shell outlives the drawer", "[editor][rules][bottompanel][terminal]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    std::unique_ptr<RulesBottomPanel> panel = std::make_unique<RulesBottomPanel>(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const int panelWidth  = 600;
    const int panelHeight = 300;

    const std::vector<ScriptDiagnostic> oneError { { "unknown name 'missingName'", 6, 9, 1 } };

    ruleState.ensureDefaultRule();

    panel->setLookAndFeel(&lookAndFeel);
    panel->setSize(panelWidth, panelHeight);
    panel->showCompileResult(ruleState.activeRuleId, "Default", oneError);

    REQUIRE(panel->errorLogPane.onSendToTerminal != nullptr);

    panel->errorLogPane.onSendToTerminal();

    const int          childId  = terminalSession.pty.childId;
    const juce::String rulePath = workspace.relativePathOf(ruleState.activeRuleId);
    const juce::String summary  = panel->errorLogPane.problemSummary(workspace);

    CHECK(panel->drawer.activeTab == RulesBottomPanel::terminalTab);
    CHECK(terminalSession.status == ArsNovaUI::TerminalSession::Status::Running);
    CHECK(workspace.opened);
    CHECK(rulePath.isNotEmpty());
    CHECK(summary.contains(rulePath + ":6:9 unknown name 'missingName'"));

    panel->setLookAndFeel(nullptr);
    panel.reset();

    CHECK(kill(childId, 0) == 0);
    CHECK(terminalSession.onStatusChanged == nullptr);
    CHECK(terminalSession.onScreenChanged == nullptr);

    terminalSession.stop();

    CHECK(kill(childId, 0) == -1);
    CHECK(terminalSession.status == ArsNovaUI::TerminalSession::Status::Ended);
}

TEST_CASE("opening the rules drawer does not report drops that happened before it opened", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    bridge.console.overflowed.store(true);
    bridge.faults.overflowed.store(true);
    bridge.consoleNotesDropped.store(true);
    bridge.consoleEventsDeferred.store(true);

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    panel.drainBridge();

    for (const ArsNovaUI::LogConsoleView::Entry& entry : panel.consolePane.log.entries) {
        CHECK(entry.severity != ArsNovaUI::LogConsoleView::Severity::Warning);
    }
}

TEST_CASE("the rules drawer reports a full fault queue", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    bool reported = false;

    bridge.faults.overflowed.store(true);

    panel.drainBridge();

    for (const ArsNovaUI::LogConsoleView::Entry& entry : panel.consolePane.log.entries) {
        if (entry.category == "fault" && entry.severity == ArsNovaUI::LogConsoleView::Severity::Warning) {
            reported = true;
        }
    }

    CHECK(reported);
}

TEST_CASE("a fault from a script that has since been replaced is not shown", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const std::uint64_t replacedGeneration = 4;
    const std::uint64_t liveGeneration     = 5;

    BridgeCommands::RuntimeFaultCommand staleFault;

    staleFault.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    staleFault.fault.scriptGeneration = replacedGeneration;
    staleFault.fault.callDepth        = 1;

    panel.debugSession.liveGeneration = liveGeneration;

    bridge.faults.push(staleFault);

    panel.drainBridge();

    CHECK(panel.errorLogPane.faults.empty());
    CHECK(panel.drawer.tabs[RulesBottomPanel::errorsTab].badgeCount == 0);
}

TEST_CASE("a print cut short by a fault is not joined onto the next print", "[editor][rules][bottompanel]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const int cutValue  = 1;
    const int nextValue = 2;

    BridgeCommands::ConsoleCommand cutPiece  { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Int, 0, 0, 0, -1, cutValue, 0.0, 0 };
    BridgeCommands::ConsoleCommand nextPiece { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Int, 0, 0, 0, -1, nextValue, 0.0, 2 };
    BridgeCommands::ConsoleCommand lineEnd   { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::LineEnd, 0, 0, 0, -1, 0, 0.0, 3 };

    BridgeCommands::RuntimeFaultCommand fault;

    fault.fault.kind      = ScriptFaultKind::StepBudgetExceeded;
    fault.fault.callDepth = 1;
    fault.sequence        = 1;

    bridge.console.push(cutPiece);
    bridge.console.push(nextPiece);
    bridge.console.push(lineEnd);

    bridge.faults.push(fault);

    panel.drainBridge();

    REQUIRE_FALSE(panel.consolePane.log.entries.empty());

    CHECK(panel.consolePane.log.entries.back().text == juce::String(nextValue));
}

TEST_CASE("the drawer writes the current problems and the Console's lines into an opened workspace", "[editor][rules][bottompanel][workspace]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    const std::vector<ScriptDiagnostic> twoErrors { { "first", 1, 1, 1 }, { "second", 2, 3, 1 } };

    ruleState.ensureDefaultRule();

    workspace.open();

    panel.showCompileResult(ruleState.activeRuleId, "Default", twoErrors);
    panel.consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Info, "build", "hello" });
    panel.exportReports();

    const juce::File reports = workspace.directory.getChildFile(".sequencetree");

    const juce::var diagnostics = juce::JSON::parse(reports.getChildFile("diagnostics.json").loadFileAsString());

    REQUIRE(diagnostics["compileErrors"].size() == 2);

    const juce::var secondError = diagnostics["compileErrors"][1];

    CHECK(secondError["file"].toString() == workspace.relativePathOf(ruleState.activeRuleId));
    CHECK(static_cast<int>(secondError["line"]) == 2);
    CHECK(static_cast<int>(secondError["column"]) == 3);
    CHECK(secondError["message"].toString() == "second");
    CHECK(reports.getChildFile("console.log").loadFileAsString().contains("[build] hello"));
}

TEST_CASE("the Console shows prints and faults in the order the audio thread sent them", "[editor][rules][bottompanel][console]")
{
    TraversalRuleState ruleState;

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

    BridgeCommands::RuntimeFaultCommand fault;

    ruleState.ensureDefaultRule();
    ruleState.setRuleSource(ruleState.activeRuleId, printingRule, nullptr);

    REQUIRE(publisher.publishActiveTraversalRule().succeeded());

    const RTScript& script = *publisher.getPublished()->traversalScript;

    const std::size_t mainIndex = static_cast<std::size_t>(script.mainFunction);

    const BridgeCommands::ConsoleCommand number  { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Int, script.generation, 3, 0, 1, 60, 0.0, 2 };
    const BridgeCommands::ConsoleCommand lineEnd { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::LineEnd, script.generation, 3, 0, 1, 0, 0.0, 3 };

    fault.fault.kind             = ScriptFaultKind::StepBudgetExceeded;
    fault.fault.scriptGeneration = script.generation;
    fault.fault.callStack[0]     = script.functions[mainIndex].entry;
    fault.fault.callDepth        = 1;
    fault.sequence               = 1;

    bridge.console.push(number);
    bridge.console.push(lineEnd);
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

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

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

    AudioSnapshotPublisher publisher { ruleState };

    AudioUIBridge bridge;

    std::atomic<bool> playing { false };

    juce::UndoManager undoManager;

    juce::ValueTree patch { ValueTreeIdentifiers::Patch };

    TemporaryFolder temporary;

    ProjectWorkspaceSync workspace { ruleState, undoManager, patch, temporary.folder };

    ArsNovaUI::TerminalSession terminalSession;

    RulesBottomPanel panel(ruleState, publisher, bridge, playing, workspace, terminalSession);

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
    const int noRun = -1;
    const int pitch = 60;

    ScriptConsolePane consolePane;

    RulesDebugSession session;

    const BridgeCommands::ConsoleCommand number  { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::Int, 0, noRun, 0, 1, pitch };
    const BridgeCommands::ConsoleCommand lineEnd { BridgeCommands::ConsoleKind::Print, ScriptPrintKind::LineEnd, 0, noRun, 0, 1, 0 };

    consolePane.addCommand(number, session);
    consolePane.addCommand(lineEnd, session);

    REQUIRE_FALSE(consolePane.log.entries.empty());

    CHECK(consolePane.log.entries.back().text == "60");
    CHECK(consolePane.log.entries.back().category == "script");
}
