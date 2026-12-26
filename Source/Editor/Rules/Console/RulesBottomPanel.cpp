module SequenceTree.Editor;

RulesBottomPanel::RulesBottomPanel(TraversalRuleState& ruleState, ActiveRulePublisher& activeRule, AudioUIBridge& audioBridge, const std::atomic<bool>& isPlaying, ProjectWorkspaceSync& workspace, KitUI::TerminalSession& terminalSession)
    : terminalPane      (workspace, terminalSession),
      drawer            ({ { "Console", &consolePane }, { "Errors", &errorLogPane }, { "Terminal", &terminalPane } }),
      traversalRuleState(ruleState),
      activeRule        (activeRule),
      bridge            (audioBridge),
      workspaceSync     (workspace),
      playing           (isPlaying)
{
    const Snapshot* const published = activeRule.snapshots.handOff.published.get();

    wasPlaying = playing.load();

    drainedConsole.reserve(AudioUIBridge::consoleCapacity);
    drainedFaults.reserve(AudioUIBridge::faultCapacity);

    configureCallbacks();
    wireWorkspace();

    bridge.console.takeDroppedCount();
    bridge.faults .takeDroppedCount();

    bridge.consoleNotesDropped.store(false);
    bridge.consoleEventsDeferred.store(false);
    bridge.consoleFlagStartsRushed.store(false);

    // Discarding old console messages alone leaves their text in the separate buffer. Reading
    // each line releases its space for new output.
    bridge.console.drain([this](const BridgeCommands::ConsoleCommand& command) { readConsoleText(command); });
    bridge.faults.drain([](const BridgeCommands::RuntimeFaultCommand&) {});

    if (published != nullptr && published->traversalScript != nullptr) {
        scriptPublished(published->scriptRuleId, *published->traversalScript);
    }

    addAndMakeVisible(drawer);

    startTimer(drainIntervalMs);
}

RulesBottomPanel::~RulesBottomPanel()
{
    stopTimer();

    activeRule.onScriptPublished = nullptr;

    workspaceSync.onExternalChange   = nullptr;
    workspaceSync.onDirectoryChanged = nullptr;

    bridge.runtimeTraceEnabled.store(false, std::memory_order_relaxed);
}

void RulesBottomPanel::resized()
{
    drawer.setBounds(getLocalBounds());
}

void RulesBottomPanel::showCompileResult(std::optional<int> ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics)
{
    const auto isError = [] (const ScriptDiagnostic& diagnostic) { return diagnostic.severity == ScriptDiagnostic::Severity::Error; };

    const int errorCount = static_cast<int>(std::ranges::count_if(diagnostics, isError));

    const juce::String failedText = "'" + ruleName + "' does not compile (errors: " + juce::String(errorCount) + ")";

    if (errorCount > 0 && errorCount != compileErrorCount) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Error, "build", failedText });
    }

    compileErrorCount = errorCount;
    exportPending     = true;

    errorLogPane.showDiagnostics(ruleId, ruleName, diagnostics);

    refreshStatus();
}

void RulesBottomPanel::showStatus(const juce::String& text, KitUI::BottomDrawer::StatusTone tone)
{
    compileStatus = text;
    compileTone   = tone;

    refreshStatus();
}

void RulesBottomPanel::drainBridge()
{
    const bool consoleDropped = bridge.console.takeDroppedCount() > 0;
    const bool faultsDropped  = bridge.faults .takeDroppedCount() > 0;

    if (consoleDropped) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Warning, "console", "some lines were dropped because the console fell behind" });
    }

    if (faultsDropped) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Warning, "fault", "some faults were dropped because the Errors pane fell behind" });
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

    if (consoleCount > 0 || faultCount > 0) {
        exportPending = true;
    }

    if (consoleCount > 0 && (drawer.state == KitUI::BottomDrawer::State::Collapsed || drawer.activeTab != consoleTab)) {
        drawer.tabs[consoleTab].hasActivity = true;

        drawer.repaint();
    }
}

void RulesBottomPanel::exportReports()
{
    const KitUI::LogConsoleView& log = consolePane.log;

    const juce::var diagnostics = errorLogPane.problemReport(workspaceSync);

    const int entryCount = static_cast<int>(log.entries.size());
    const int firstEntry = juce::jmax(0, entryCount - consoleTailLines);

    juce::StringArray consoleLines;

    for (int entryIndex = firstEntry; entryIndex < entryCount; ++entryIndex) {
        const KitUI::LogConsoleView::Entry& entry = log.entries[static_cast<std::size_t>(entryIndex)];

        consoleLines.add("[" + entry.category + "] " + entry.text);
    }

    workspaceSync.writeReports(diagnostics, consoleLines);

    exportPending = false;
    lastExportMs  = juce::Time::getMillisecondCounter();
}

void RulesBottomPanel::timerCallback()
{
    const bool consoleOpen = drawer.state == KitUI::BottomDrawer::State::Expanded && drawer.activeTab == consoleTab;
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
    activeRule.onScriptPublished = [this](int ruleId, const ScriptProgram& script) { scriptPublished(ruleId, script); };

    consolePane.onOpenErrorLogRequested = [this](int) { drawer.showTab(errorsTab); };

    drawer.onTabShown = [this](int tabIndex) {
        const int tabCount = static_cast<int>(drawer.tabs.size());

        const bool shellRunning = terminalPane.session.status == KitUI::TerminalSession::Status::Running;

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
        if (drawer.statusTone == KitUI::BottomDrawer::StatusTone::Error) {
            drawer.showTab(errorsTab);

            return;
        }

        drawer.showTab(consoleTab);
    };
}

void RulesBottomPanel::wireWorkspace()
{
    workspaceSync.onExternalChange = [this](const juce::String& message) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Info, "sync", message });

        exportPending = true;
    };

    workspaceSync.onDirectoryChanged = [this] { terminalPane.showStatus(); };

    terminalPane.onShellActivityChanged = [this](bool running) {
        const bool terminalHidden = drawer.state == KitUI::BottomDrawer::State::Collapsed || drawer.activeTab != terminalTab;

        drawer.tabs[terminalTab].hasActivity = running && terminalHidden;

        drawer.repaint();
    };

    terminalPane.showStatus();
}

void RulesBottomPanel::showFault(const BridgeCommands::RuntimeFaultCommand& command)
{
    const bool fromReplacedScript = command.fault.scriptGeneration < debugSession.liveGeneration;

    const RulesDebugSession::Entry* const entry  = debugSession.find(command.fault.scriptGeneration);
    const std::vector<RulesDebugSession::Frame> frames = debugSession.framesOf(command.fault);

    juce::String faultedRuleName;
    juce::String text = ErrorLogPane::faultReason(command.fault);

    if (fromReplacedScript && entry == nullptr) {
        return;
    }

    if (entry != nullptr && entry->ruleId.has_value()) {
        faultedRuleName = ruleName(*entry->ruleId);
    }

    if (! frames.empty()) {
        text << " at Ln " << juce::String(frames.front().line);
    }

    if (fromReplacedScript) {
        text << " in the script that played before";
    }

    text << " - click to see the trace";

    const int faultIndex = errorLogPane.addFault(command, debugSession, faultedRuleName);

    const std::size_t addedIndex = static_cast<std::size_t>(faultIndex);

    if (errorLogPane.faults[addedIndex].repeatCount == 1) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Error, "fault", text, faultIndex });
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
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Info, "playback", "started" });
    }

    if (! playingNow && wasPlaying) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Info, "playback", "stopped" });
    }

    if (notesDropped) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Warning, "playback", "too many notes at once: some were left out of the host's MIDI buffer" });
    }

    if (eventsDeferred) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Warning, "playback", "playback fell behind: some notes started a moment late" });
    }

    if (flagStartsRushed) {
        consolePane.addReport({ KitUI::LogConsoleView::Severity::Warning, "playback", "too many delayed traversal starts: a flag started its traversal at once" });
    }

    wasPlaying = playingNow;
}

void RulesBottomPanel::scriptPublished(int ruleId, const ScriptProgram& script)
{
    const juce::String text = "'" + ruleName(ruleId) + "' is playing";

    std::optional<int> publishedRule;

    if (ruleId != TraversalInfo::noActiveRuleId) {
        publishedRule = ruleId;
    }

    debugSession.remember(script.generation, publishedRule);

    errorLogPane.clearStaleFaults(script.generation);

    consolePane.addReport({ KitUI::LogConsoleView::Severity::Success, "build", text });

    exportPending = true;

    refreshStatus();

    if (onScriptPublished != nullptr) {
        onScriptPublished();
    }
}

void RulesBottomPanel::refreshStatus()
{
    const int faultCount = static_cast<int>(errorLogPane.faults.size());

    juce::String text = compileStatus;

    KitUI::BottomDrawer::StatusTone tone = compileTone;

    if (compileErrorCount == 0 && faultCount == 1) {
        text = "1 runtime fault";
        tone = KitUI::BottomDrawer::StatusTone::Error;
    }

    if (compileErrorCount == 0 && faultCount > 1) {
        text = juce::String(faultCount) + " runtime faults";
        tone = KitUI::BottomDrawer::StatusTone::Error;
    }

    drawer.tabs[errorsTab].badgeCount = compileErrorCount + faultCount;
    drawer.statusText                 = text;
    drawer.statusTone                 = tone;

    drawer.repaint();
}

juce::String RulesBottomPanel::ruleName(int ruleId) const
{
    const juce::ValueTree rule = JuceKit::CanvasTree::withId(traversalRuleState.rules, ruleId);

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
