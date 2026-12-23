export module SequenceTree.Editor:ScriptConsolePane;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    ScriptConsolePane displays messages in the rules window. RulesBottomPanel supplies printed
    script text, playback events and reports about the editor or the running rule. The user can
    choose which of these kinds of message to show, or pause the pane so no new ones appear.

    Selecting a fault asks RulesBottomPanel to open the Errors pane for that fault.
*/

export class ScriptConsolePane : public juce::Component
{
public:

    ScriptConsolePane();

    void resized() override;

    void addCommand(const BridgeCommands::ConsoleCommand& command, const juce::String& text);
    void addReport (const KitUI::LogConsoleView::Entry& entry);

    static constexpr int toolbarHeight = 18;
    static constexpr int toggleInset   = 8;
    static constexpr int toggleSpacing = 12;

    static constexpr const char* scriptCategory = "script";

    std::function<void(int)> onOpenErrorLogRequested;

    KitUI::IconButton     userToggle;
    KitUI::IconButton     runtimeToggle;
    KitUI::IconButton     lifecycleToggle;
    KitUI::ButtonPane     controls;
    KitUI::LogConsoleView log;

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
