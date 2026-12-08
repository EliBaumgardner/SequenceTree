#include "ScriptConsolePane.h"

ScriptConsolePane::ScriptConsolePane()
{
    configureToolbar();

    log.onActionClicked = [this](int actionId) {
        if (onOpenErrorLogRequested != nullptr) {
            onOpenErrorLogRequested(actionId);
        }
    };

    addAndMakeVisible(toolbar);
    addAndMakeVisible(log);
}

void ScriptConsolePane::resized()
{
    auto bounds = getLocalBounds();

    toolbar.setBounds(bounds.removeFromTop(toolbarHeight).withWidth(toolbarWidth));
    log.setBounds(bounds);
}

void ScriptConsolePane::addCommand(const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session)
{
    const bool isPrint = command.kind == BridgeCommands::ConsoleKind::Print;

    if (paused) {
        return;
    }

    if (isPrint && showUser) {
        addPrint(command, session);
    }

    if (! isPrint && showRuntime) {
        addTrace(command);
    }
}

void ScriptConsolePane::addReport(const ArsNovaUI::LogConsoleView::Entry& entry)
{
    if (paused || ! showLifecycle) {
        return;
    }

    log.append(entry);
}

void ScriptConsolePane::configureToolbar()
{
    ArsNovaUI::IconButton& userChip      = toolbar.addButton("Show what scripts print");
    ArsNovaUI::IconButton& runtimeChip   = toolbar.addButton("Follow each walk's steps while the console is open");
    ArsNovaUI::IconButton& lifecycleChip = toolbar.addButton("Show builds, faults and other reports");
    ArsNovaUI::IconButton& pauseButton   = toolbar.addButton("Stop adding lines until pressed again");
    ArsNovaUI::IconButton& clearButton   = toolbar.addButton("Clear the console");

    toolbar.look = ArsNovaUI::ButtonPane::Look::Flat;

    userChip.setText("User");
    userChip.setSelected(showUser);

    userChip.onClick = [this, &userChip] {
        showUser = ! showUser;

        userChip.setSelected(showUser);

        pendingLine.clear();
    };

    runtimeChip.setText("Runtime");

    runtimeChip.onClick = [this, &runtimeChip] {
        showRuntime = ! showRuntime;

        runtimeChip.setSelected(showRuntime);
    };

    lifecycleChip.setText("Lifecycle");
    lifecycleChip.setSelected(showLifecycle);

    lifecycleChip.onClick = [this, &lifecycleChip] {
        showLifecycle = ! showLifecycle;

        lifecycleChip.setSelected(showLifecycle);
    };

    pauseButton.setText("Pause");

    pauseButton.onClick = [this, &pauseButton] {
        paused = ! paused;

        pauseButton.setSelected(paused);

        pendingLine.clear();
    };

    clearButton.setText("Clear");

    clearButton.onClick = [this] {
        log.clear();

        pendingLine.clear();
    };
}

void ScriptConsolePane::addPrint(const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session)
{
    const juce::String piece = pieceText(command, session);

    juce::String runCategory = "run " + juce::String(command.runId);

    if (command.runId < 0) {
        runCategory = scriptCategory;
    }

    if (command.printKind == ScriptPrintKind::Throttled) {
        log.append({ ArsNovaUI::LogConsoleView::Severity::Muted, runCategory, "more lines this call were left out" });

        return;
    }

    if (command.printKind == ScriptPrintKind::LineEnd) {
        log.append({ ArsNovaUI::LogConsoleView::Severity::Info, runCategory, pendingLine });

        pendingLine.clear();

        return;
    }

    if (pendingLine.isNotEmpty()) {
        pendingLine << " ";
    }

    pendingLine << piece;
}

void ScriptConsolePane::addTrace(const BridgeCommands::ConsoleCommand& command)
{
    const juce::String runCategory = "run " + juce::String(command.runId);
    const juce::String nodeText    = "node #" + juce::String(command.nodeId);
    const juce::String valueText   = juce::String(command.intValue);

    juce::String text;

    if (command.kind == BridgeCommands::ConsoleKind::RunStarted) {
        text = "started at " + nodeText;
    }

    if (command.kind == BridgeCommands::ConsoleKind::RunEnded) {
        text = "ended at " + nodeText;
    }

    if (command.kind == BridgeCommands::ConsoleKind::StepAdvanced) {
        text = "advance(" + valueText + ") -> " + nodeText;
    }

    if (command.kind == BridgeCommands::ConsoleKind::NotePlayed) {
        text = "played " + nodeText + " at pitch " + valueText;
    }

    if (command.kind == BridgeCommands::ConsoleKind::TreeJumped) {
        text = "jumped to the tree at " + nodeText;
    }

    log.append({ ArsNovaUI::LogConsoleView::Severity::Muted, runCategory, text });
}

juce::String ScriptConsolePane::pieceText(const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session) const
{
    switch (command.printKind) {
        case ScriptPrintKind::Text: return session.textAt(command.scriptGeneration, command.intValue);
        case ScriptPrintKind::Int:  return juce::String           (command.intValue);
        case ScriptPrintKind::Real: return juce::String           (command.realValue);
        case ScriptPrintKind::Node: return "node #" + juce::String(command.intValue);

        case ScriptPrintKind::Bool: {
            if (command.intValue != 0) {
                return "true";
            }

            return "false";
        }

        default:
            break;
    }

    return {};
}
