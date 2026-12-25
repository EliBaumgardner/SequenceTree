export module SequenceTree.Editor:ProjectTerminalPane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

/*
    ProjectTerminalPane gives the rule editor a shell in the patch's script workspace. The plugin
    keeps the session alive between windows. If saving the patch elsewhere moves the scripts, the
    pane offers to restart the shell in the new folder.
*/

class ProjectTerminalPane : public juce::Component
{
public:

    ProjectTerminalPane(ProjectWorkspaceSync& workspace, KitUI::TerminalSession& terminalSession);
    ~ProjectTerminalPane() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    void startShell();
    void showStatus();

    static constexpr int bannerHeight = 24;
    static constexpr int buttonWidth  = 120;
    static constexpr int textInset    = 8;

    static constexpr float bannerFontHeight = 12.0f;

    static constexpr const char* defaultShell  = "/bin/zsh";
    static constexpr const char* loginFlag     = "-l";
    static constexpr const char* terminalType  = "xterm-256color";
    static constexpr const char* colourSupport = "truecolor";

    std::function<void(bool)> onShellActivityChanged;

    KitUI::TerminalSession& session;

    KitUI::TerminalView terminal;
    KitUI::ButtonPane   bannerButtons;

    juce::String bannerText;

private:

    KitUI::PtySession::Launch makeLaunch() const;

    ProjectWorkspaceSync& workspaceSync;
};
