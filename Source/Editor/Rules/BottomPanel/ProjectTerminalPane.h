#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Terminal/TerminalView.h>

#include "Processor/Document/Rules/ProjectWorkspaceSync.h"

#include <functional>

/*
    ProjectTerminalPane displays a command shell in the rules window. When the user first opens
    the Terminal tab, ProjectTerminalPane::startShell starts the shell in the folder where
    ProjectWorkspaceSync keeps editable copies of the patch's rules.

    The processor owns the shell, so closing the rules window leaves the session running. The pane
    offers a restart if the patch's workspace moves.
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
