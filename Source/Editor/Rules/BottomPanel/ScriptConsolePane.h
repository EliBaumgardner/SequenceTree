#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Editors/LogConsoleView.h>

#include "Processor/Channels/BridgeCommands.h"

#include <functional>

/*
    ScriptConsolePane displays messages in the rules window. RulesBottomPanel supplies printed
    script text, playback events and reports about the editor or the running rule. The user can
    choose which streams to keep or pause incoming messages.

    Selecting a fault asks RulesBottomPanel to open the Errors pane for that fault.
*/

class ScriptConsolePane : public juce::Component
{
public:

    ScriptConsolePane();

    void resized() override;

    void addCommand(const BridgeCommands::ConsoleCommand& command, const juce::String& text);
    void addReport (const ArsNovaUI::LogConsoleView::Entry& entry);

    static constexpr int toolbarHeight = 18;
    static constexpr int toggleInset   = 8;
    static constexpr int toggleSpacing = 12;

    static constexpr const char* scriptCategory = "script";

    std::function<void(int)> onOpenErrorLogRequested;

    ArsNovaUI::IconButton     userToggle;
    ArsNovaUI::IconButton     runtimeToggle;
    ArsNovaUI::IconButton     lifecycleToggle;
    ArsNovaUI::ButtonPane     controls;
    ArsNovaUI::LogConsoleView log;

    bool showUser      = true;
    bool showRuntime   = false;
    bool showLifecycle = true;
    bool paused        = false;

private:

    void configureToggles ();
    void configureControls();
    void addPrint         (const BridgeCommands::ConsoleCommand& command, const juce::String& text);
    void addTrace         (const BridgeCommands::ConsoleCommand& command);
};
