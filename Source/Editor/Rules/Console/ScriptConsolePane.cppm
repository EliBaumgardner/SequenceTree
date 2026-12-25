export module SequenceTree.Editor:ScriptConsolePane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    ScriptConsolePane shows what a rule prints and how a voice moves through the graph, including
    steps that produce no sound. Pausing the console skips incoming lines while playback
    continues, keeping the passage under inspection in view.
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
