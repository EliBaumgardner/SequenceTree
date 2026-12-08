#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Terminal/TerminalView.h>

#include "Processor/Document/ProjectWorkspaceSync.h"

#include <functional>

/*
    The Terminal pane of the rules window's bottom drawer: the user's own login shell, started in
    the folder that mirrors the patch's rules, so Claude Code or any other command-line tool run
    there reads and edits the rules as files and finds the current problems and Console lines
    beside them. The shell starts the first time the pane is shown, which is also when the folder
    is first written, and it is told where the folder is, the patch's name and the playing rule's
    file. The shell belongs to the processor and outlives the pane: a pane made while it runs shows
    it as it is.

    A strip across the top appears when the shell is not running in the current folder: when a
    host refuses to start it, when it has ended, or when saving or loading a patch moved the folder
    while it ran. Its button starts the shell again in the current folder.

    RulesBottomPanel owns it, starts it when its tab is shown and types the Errors pane's summary
    into it; it hears whether a shell is running so the tab can show activity. It listens to the
    shell's status while it exists and stops listening when it goes.
*/

class ProjectTerminalPane : public juce::Component
{
public:

    ProjectTerminalPane(ProjectWorkspaceSync& workspace, ArsNovaUI::TerminalSession& terminalSession);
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

    ArsNovaUI::TerminalSession& session;

    ArsNovaUI::TerminalView terminal;
    ArsNovaUI::ButtonPane   bannerButtons;

    juce::String bannerText;

private:

    ArsNovaUI::PtySession::Launch makeLaunch() const;

    ProjectWorkspaceSync& workspaceSync;
};
