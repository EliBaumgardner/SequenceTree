module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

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
    const KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const std::array<KitUI::IconButton*, 3> toggles { &userToggle, &runtimeToggle, &lifecycleToggle };

    const int controlsWidth = controls.idealWidth(toolbarHeight);

    juce::Rectangle<int> bounds  = getLocalBounds();
    juce::Rectangle<int> toolbar = bounds.removeFromTop(toolbarHeight);

    controls.setBounds(toolbar.removeFromRight(controlsWidth));
    log.setBounds(bounds);

    toolbar.removeFromLeft(toggleInset);

    for (KitUI::IconButton* const toggle : toggles) {
        const int toggleWidth = lookAndFeel.dotToggleWidth(toggle->state.text);

        toggle->setBounds(toolbar.removeFromLeft(toggleWidth));

        toolbar.removeFromLeft(toggleSpacing);
    }
}

void ScriptConsolePane::addCommand(const BridgeCommands::ConsoleCommand& command, const juce::String& text)
{
    const bool isPrint = command.kind == BridgeCommands::ConsoleKind::Print;

    if (paused) {
        return;
    }

    if (isPrint && showUser) {
        addPrint(command, text);
    }

    if (! isPrint && showRuntime) {
        addTrace(command);
    }
}

void ScriptConsolePane::addReport(const KitUI::LogConsoleView::Entry& entry)
{
    if (paused || ! showLifecycle) {
        return;
    }

    log.append(entry);
}

void ScriptConsolePane::configureToggles()
{
    userToggle.state.look      = KitUI::ButtonState::Look::Dot;
    runtimeToggle.state.look   = KitUI::ButtonState::Look::Dot;
    lifecycleToggle.state.look = KitUI::ButtonState::Look::Dot;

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
    KitUI::IconButton& pauseButton = controls.addButton(KitUI::IconLibrary::get().pause, "Stop adding lines until pressed again");
    KitUI::IconButton& resetButton = controls.addButton(KitUI::IconLibrary::get().reset, "Clear the console");

    controls.look       = KitUI::ButtonPane::Look::Flat;
    controls.insetRatio = 0.0f;

    pauseButton.onClick = [this, &pauseButton] {
        paused = ! paused;

        pauseButton.setSelected(paused);
    };

    resetButton.onClick = [this] {
        log.clear();
    };
}

void ScriptConsolePane::addPrint(const BridgeCommands::ConsoleCommand& command, const juce::String& text)
{
    juce::String runCategory = scriptCategory;

    if (command.runId.has_value()) {
        runCategory = "run " + juce::String(*command.runId);
    }

    if (command.printKind == ScriptPrintKind::Throttled) {
        log.append({ KitUI::LogConsoleView::Severity::Muted, runCategory, "more lines this call were left out" });

        return;
    }

    if (command.printKind == ScriptPrintKind::Dropped) {
        log.append({ KitUI::LogConsoleView::Severity::Warning, runCategory, "some lines were dropped because the console fell behind" });

        return;
    }

    log.append({ KitUI::LogConsoleView::Severity::Info, runCategory, text });
}

void ScriptConsolePane::addTrace(const BridgeCommands::ConsoleCommand& command)
{
    const juce::String valueText = juce::String(command.intValue);

    juce::String runCategory = scriptCategory;
    juce::String nodeText    = "no node";
    juce::String text;

    if (command.runId.has_value()) {
        runCategory = "run " + juce::String(*command.runId);
    }

    if (command.nodeId.has_value()) {
        nodeText = "node #" + juce::String(std::to_underlying(*command.nodeId));
    }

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

    log.append({ KitUI::LogConsoleView::Severity::Muted, runCategory, text });
}

