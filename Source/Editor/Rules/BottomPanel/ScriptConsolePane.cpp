#include "ScriptConsolePane.h"

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/IconLibrary.h>

#include <array>

ScriptConsolePane::ScriptConsolePane()
{
    configureToggles();
    configureControls();

    log.onActionClicked = [this](int actionId) {
        if (onOpenErrorLogRequested != nullptr) {
            onOpenErrorLogRequested(actionId);
        }
    };

    addAndMakeVisible(userToggle);
    addAndMakeVisible(runtimeToggle);
    addAndMakeVisible(lifecycleToggle);
    addAndMakeVisible(controls);
    addAndMakeVisible(log);
}

void ScriptConsolePane::resized()
{
    const ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const std::array<ArsNovaUI::IconButton*, 3> toggles { &userToggle, &runtimeToggle, &lifecycleToggle };

    const int controlsWidth = controls.idealWidth(toolbarHeight);

    juce::Rectangle<int> bounds  = getLocalBounds();
    juce::Rectangle<int> toolbar = bounds.removeFromTop(toolbarHeight);

    controls.setBounds(toolbar.removeFromRight(controlsWidth));
    log.setBounds(bounds);

    toolbar.removeFromLeft(toggleInset);

    for (ArsNovaUI::IconButton* const toggle : toggles) {
        const int toggleWidth = lookAndFeel.dotToggleWidth(toggle->state.text);

        toggle->setBounds(toolbar.removeFromLeft(toggleWidth));

        toolbar.removeFromLeft(toggleSpacing);
    }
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

void ScriptConsolePane::configureToggles()
{
    userToggle.state.look      = ArsNovaUI::ButtonState::Look::Dot;
    runtimeToggle.state.look   = ArsNovaUI::ButtonState::Look::Dot;
    lifecycleToggle.state.look = ArsNovaUI::ButtonState::Look::Dot;

    userToggle.setText("User");
    runtimeToggle.setText("Runtime");
    lifecycleToggle.setText("Lifecycle");

    userToggle.setTooltip("Show what scripts print");
    runtimeToggle.setTooltip("Follow each walk's steps while the console is open");
    lifecycleToggle.setTooltip("Show builds, playback, faults and other reports");

    userToggle.setSelected(showUser);
    runtimeToggle.setSelected(showRuntime);
    lifecycleToggle.setSelected(showLifecycle);

    userToggle.onClick = [this] {
        showUser = ! showUser;

        userToggle.setSelected(showUser);

        pendingLine.clear();
    };

    runtimeToggle.onClick = [this] {
        showRuntime = ! showRuntime;

        runtimeToggle.setSelected(showRuntime);
    };

    lifecycleToggle.onClick = [this] {
        showLifecycle = ! showLifecycle;

        lifecycleToggle.setSelected(showLifecycle);
    };
}

void ScriptConsolePane::configureControls()
{
    ArsNovaUI::IconButton& pauseButton = controls.addButton(ArsNovaUI::IconLibrary::get().pause, "Stop adding lines until pressed again");
    ArsNovaUI::IconButton& resetButton = controls.addButton(ArsNovaUI::IconLibrary::get().reset, "Clear the console");

    controls.look       = ArsNovaUI::ButtonPane::Look::Flat;
    controls.insetRatio = 0.0f;

    pauseButton.onClick = [this, &pauseButton] {
        paused = ! paused;

        pauseButton.setSelected(paused);

        pendingLine.clear();
    };

    resetButton.onClick = [this] {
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
