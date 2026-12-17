module;

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

RulesBottomPanel::RulesBottomPanel(TraversalRuleState& ruleState, AudioSnapshotPublisher& publisher, AudioUIBridge& audioBridge, const std::atomic<bool>& isPlaying, ProjectWorkspaceSync& workspace, ArsNovaUI::TerminalSession& terminalSession)
    : terminalPane      (workspace, terminalSession),
      drawer            ({ { "Console", &consolePane }, { "Errors", &errorLogPane }, { "Terminal", &terminalPane } }),
      traversalRuleState(ruleState),
      snapshots         (publisher),
      bridge            (audioBridge),
      workspaceSync     (workspace),
      playing           (isPlaying)
{
    const Snapshot* const published = snapshots.getPublished();

    wasPlaying = playing.load();

    drainedConsole.reserve(AudioUIBridge::consoleCapacity);
    drainedFaults.reserve(AudioUIBridge::faultCapacity);

    configureCallbacks();
    wireWorkspace();

    bridge.console.overflowed.store(false);
    bridge.faults.overflowed.store(false);
    bridge.consoleNotesDropped.store(false);
    bridge.consoleEventsDeferred.store(false);
    bridge.consoleFlagStartsRushed.store(false);

    bridge.console.drain([this](const BridgeCommands::ConsoleCommand& command) { readConsoleText(command); });
    bridge.faults.drain([](const BridgeCommands::RuntimeFaultCommand&) {});

    if (published != nullptr && published->traversalScript != nullptr) {
        scriptPublished(traversalRuleState.activeRuleId, *published->traversalScript);
    }

    addAndMakeVisible(drawer);

    startTimer(drainIntervalMs);
}

RulesBottomPanel::~RulesBottomPanel()
{
    stopTimer();

    snapshots.onScriptPublished = nullptr;

    workspaceSync.onExternalChange   = nullptr;
    workspaceSync.onDirectoryChanged = nullptr;

    bridge.runtimeTraceEnabled.store(false, std::memory_order_relaxed);
}

void RulesBottomPanel::resized()
{
    drawer.setBounds(getLocalBounds());
}

void RulesBottomPanel::showCompileResult(int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics)
{
    const auto isError = [] (const ScriptDiagnostic& diagnostic) { return diagnostic.severity == ScriptDiagnostic::Severity::Error; };

    const int errorCount = static_cast<int>(std::ranges::count_if(diagnostics, isError));

    const juce::String failedText = "'" + ruleName + "' does not compile (errors: " + juce::String(errorCount) + ")";

    if (errorCount > 0 && errorCount != compileErrorCount) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Error, "build", failedText });
    }

    compileErrorCount = errorCount;

    errorLogPane.showDiagnostics(ruleId, ruleName, diagnostics);

    refreshStatus();
}

void RulesBottomPanel::showStatus(const juce::String& text, ArsNovaUI::BottomDrawer::StatusTone tone)
{
    compileStatus = text;
    compileTone   = tone;

    refreshStatus();
}

void RulesBottomPanel::drainBridge()
{
    const bool consoleDropped = bridge.console.overflowed.exchange(false);
    const bool faultsDropped  = bridge.faults.overflowed.exchange(false);

    if (consoleDropped) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Warning, "console", "some lines were dropped because the console fell behind" });
    }

    if (faultsDropped) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Warning, "fault", "some faults were dropped because the Errors pane fell behind" });
    }

    reportPlayback();

    drainedConsole.clear();
    drainedFaults.clear();

    bridge.console.drain([this](const BridgeCommands::ConsoleCommand& command) { drainedConsole.push_back({ command, readConsoleText(command) }); });
    bridge.faults.drain([this](const BridgeCommands::RuntimeFaultCommand& command) { drainedFaults.push_back(command); });

    const std::size_t consoleCount = drainedConsole.size();
    const std::size_t faultCount   = drainedFaults.size();

    deliverDrained();

    if (faultCount > 0) {
        errorLogPane.rebuildRows();

        refreshStatus();
    }

    if (consoleCount > 0) {
        exportPending = true;
    }

    if (consoleCount > 0 && (drawer.state == ArsNovaUI::BottomDrawer::State::Collapsed || drawer.activeTab != consoleTab)) {
        drawer.tabs[consoleTab].hasActivity = true;

        drawer.repaint();
    }
}

void RulesBottomPanel::exportReports()
{
    const ArsNovaUI::LogConsoleView& log = consolePane.log;

    const juce::var diagnostics = errorLogPane.problemReport(workspaceSync);

    const int entryCount = static_cast<int>(log.entries.size());
    const int firstEntry = juce::jmax(0, entryCount - consoleTailLines);

    juce::StringArray consoleLines;

    for (int entryIndex = firstEntry; entryIndex < entryCount; ++entryIndex) {
        const ArsNovaUI::LogConsoleView::Entry& entry = log.entries[static_cast<std::size_t>(entryIndex)];

        consoleLines.add("[" + entry.category + "] " + entry.text);
    }

    workspaceSync.writeReports(diagnostics, consoleLines);

    exportPending = false;
    lastExportMs  = juce::Time::getMillisecondCounter();
}

void RulesBottomPanel::timerCallback()
{
    const bool consoleOpen = drawer.state == ArsNovaUI::BottomDrawer::State::Expanded && drawer.activeTab == consoleTab;
    const bool following   = isShowing() && consoleOpen && consolePane.showRuntime;

    const juce::uint32 now = juce::Time::getMillisecondCounter();

    const int sinceExportMs = static_cast<int>(now - lastExportMs);

    bridge.runtimeTraceEnabled.store(following, std::memory_order_relaxed);

    drainBridge();

    if (exportPending && workspaceSync.opened && sinceExportMs >= exportIntervalMs) {
        exportReports();
    }
}

void RulesBottomPanel::configureCallbacks()
{
    snapshots.onScriptPublished = [this](int ruleId, const ScriptProgram& script) { scriptPublished(ruleId, script); };

    consolePane.onOpenErrorLogRequested = [this](int) { drawer.showTab(errorsTab); };

    drawer.onTabShown = [this](int tabIndex) {
        const int tabCount = static_cast<int>(drawer.tabs.size());

        const bool shellRunning = terminalPane.session.status == ArsNovaUI::TerminalSession::Status::Running;

        drawer.tabs[terminalTab].hasActivity = shellRunning && tabIndex != terminalTab;

        if (tabIndex >= 0 && tabIndex < tabCount) {
            const std::size_t shownTab = static_cast<std::size_t>(tabIndex);

            drawer.tabs[shownTab].hasActivity = false;
        }

        if (tabIndex == terminalTab) {
            terminalPane.startShell();
        }

        if (tabIndex == terminalTab && terminalPane.terminal.isShowing()) {
            terminalPane.terminal.grabKeyboardFocus();
        }
    };

    drawer.onStatusClicked = [this] {
        if (drawer.statusTone == ArsNovaUI::BottomDrawer::StatusTone::Error) {
            drawer.showTab(errorsTab);

            return;
        }

        drawer.showTab(consoleTab);
    };
}

void RulesBottomPanel::wireWorkspace()
{
    workspaceSync.onExternalChange = [this](const juce::String& message) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Info, "sync", message });

        exportPending = true;
    };

    workspaceSync.onDirectoryChanged = [this] { terminalPane.showStatus(); };

    terminalPane.onShellActivityChanged = [this](bool running) {
        const bool terminalHidden = drawer.state == ArsNovaUI::BottomDrawer::State::Collapsed || drawer.activeTab != terminalTab;

        drawer.tabs[terminalTab].hasActivity = running && terminalHidden;

        drawer.repaint();
    };

    terminalPane.showStatus();
}

void RulesBottomPanel::showFault(const BridgeCommands::RuntimeFaultCommand& command)
{
    if (command.fault.scriptGeneration < debugSession.liveGeneration) {
        return;
    }

    const RulesDebugSession::Entry* const entry  = debugSession.find(command.fault.scriptGeneration);
    const std::vector<RulesDebugSession::Frame> frames = debugSession.framesOf(command.fault);

    int ruleId = -1;

    juce::String text = ErrorLogPane::faultReason(command.fault);

    if (entry != nullptr) {
        ruleId = entry->ruleId;
    }

    if (! frames.empty()) {
        text << " at Ln " << juce::String(frames.front().line);
    }

    text << " - click to see the trace";

    const int faultIndex = errorLogPane.addFault(command, debugSession, ruleName(ruleId));

    const std::size_t addedIndex = static_cast<std::size_t>(faultIndex);

    if (errorLogPane.faults[addedIndex].repeatCount == 1) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Error, "fault", text, faultIndex });
    }
}

void RulesBottomPanel::deliverDrained()
{
    const std::size_t consoleCount = drainedConsole.size();
    const std::size_t faultCount   = drainedFaults.size();

    std::size_t consoleIndex = 0;
    std::size_t faultIndex   = 0;

    while (consoleIndex < consoleCount || faultIndex < faultCount) {
        const bool faultsLeft   = faultIndex < faultCount;
        const bool consoleFirst = consoleIndex < consoleCount && (! faultsLeft || drainedConsole[consoleIndex].command.sequence < drainedFaults[faultIndex].sequence);

        if (consoleFirst) {
            consolePane.addCommand(drainedConsole[consoleIndex].command, drainedConsole[consoleIndex].text);

            ++consoleIndex;
        }
        else {
            showFault(drainedFaults[faultIndex]);

            ++faultIndex;
        }
    }
}

void RulesBottomPanel::reportPlayback()
{
    const bool playingNow = playing.load();

    const bool notesDropped     = bridge.consoleNotesDropped.exchange(false);
    const bool eventsDeferred   = bridge.consoleEventsDeferred.exchange(false);
    const bool flagStartsRushed = bridge.consoleFlagStartsRushed.exchange(false);

    if (playingNow && ! wasPlaying) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Info, "playback", "started" });
    }

    if (! playingNow && wasPlaying) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Info, "playback", "stopped" });
    }

    if (notesDropped) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Warning, "playback", "too many notes at once: some were left out of the host's MIDI buffer" });
    }

    if (eventsDeferred) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Warning, "playback", "playback fell behind: some notes started a moment late" });
    }

    if (flagStartsRushed) {
        consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Warning, "playback", "too many delayed traversal starts: a flag started its traversal at once" });
    }

    wasPlaying = playingNow;
}

void RulesBottomPanel::scriptPublished(int ruleId, const ScriptProgram& script)
{
    const juce::String text = "'" + ruleName(ruleId) + "' is playing";

    debugSession.remember(script.generation, ruleId);

    errorLogPane.clearStaleFaults(script.generation);

    consolePane.addReport({ ArsNovaUI::LogConsoleView::Severity::Success, "build", text });

    refreshStatus();
}

void RulesBottomPanel::refreshStatus()
{
    const int faultCount = static_cast<int>(errorLogPane.faults.size());

    juce::String text = compileStatus;

    ArsNovaUI::BottomDrawer::StatusTone tone = compileTone;

    if (compileErrorCount == 0 && faultCount == 1) {
        text = "1 runtime fault";
        tone = ArsNovaUI::BottomDrawer::StatusTone::Error;
    }

    if (compileErrorCount == 0 && faultCount > 1) {
        text = juce::String(faultCount) + " runtime faults";
        tone = ArsNovaUI::BottomDrawer::StatusTone::Error;
    }

    drawer.tabs[errorsTab].badgeCount = compileErrorCount + faultCount;
    drawer.statusText                 = text;
    drawer.statusTone                 = tone;
    exportPending                     = true;

    drawer.repaint();
}

juce::String RulesBottomPanel::ruleName(int ruleId) const
{
    const juce::ValueTree rule = traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, ruleId);

    const RuleProperties properties(rule);

    return properties.ruleName;
}

juce::String RulesBottomPanel::readConsoleText(const BridgeCommands::ConsoleCommand& command)
{
    if (command.kind != BridgeCommands::ConsoleKind::Print) {
        return {};
    }

    return bridge.consoleText.read(command.textStart, command.textLength);
}
