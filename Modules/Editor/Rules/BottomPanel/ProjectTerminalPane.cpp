module;

#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Interface;
import SequenceTree.Processor;

ProjectTerminalPane::ProjectTerminalPane(ProjectWorkspaceSync& workspace, ArsNovaUI::TerminalSession& terminalSession)
    : session      (terminalSession),
      terminal     (terminalSession),
      workspaceSync(workspace)
{
    ArsNovaUI::IconButton& restartButton = bannerButtons.addButton("Start the shell again in this patch's workspace");

    bannerButtons.look = ArsNovaUI::ButtonPane::Look::Flat;

    restartButton.setText("Restart shell");

    restartButton.onClick = [this] {
        session.stop();

        startShell();
    };

    session.onStatusChanged = [this] { showStatus(); };

    addAndMakeVisible(terminal);
    addChildComponent(bannerButtons);

    showStatus();
}

ProjectTerminalPane::~ProjectTerminalPane()
{
    session.onStatusChanged = nullptr;
}

void ProjectTerminalPane::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    juce::Rectangle<int> banner = getLocalBounds().removeFromTop(bannerHeight);

    if (bannerText.isEmpty()) {
        return;
    }

    graphics.setColour(lookAndFeel.raisedColour);
    graphics.fillRect(banner);

    banner.removeFromRight(buttonWidth);
    banner.removeFromLeft(textInset);

    graphics.setColour(lookAndFeel.softTextColour);
    graphics.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, bannerFontHeight));
    graphics.drawFittedText(bannerText, banner, juce::Justification::centredLeft, 1);
}

void ProjectTerminalPane::resized()
{
    juce::Rectangle<int> bounds = getLocalBounds();

    if (bannerText.isNotEmpty()) {
        juce::Rectangle<int> banner = bounds.removeFromTop(bannerHeight);

        bannerButtons.setBounds(banner.removeFromRight(buttonWidth));
    }

    terminal.setBounds(bounds);
}

void ProjectTerminalPane::startShell()
{
    if (session.status == ArsNovaUI::TerminalSession::Status::Running) {
        return;
    }

    workspaceSync.open();

    session.start(makeLaunch());
}

void ProjectTerminalPane::showStatus()
{
    const ArsNovaUI::TerminalSession::Status status = session.status;

    const juce::String workspacePath = workspaceSync.directory.getFullPathName();

    const bool running   = status == ArsNovaUI::TerminalSession::Status::Running;
    const bool movedAway = running && session.workingDirectory != workspacePath.toStdString();

    bannerText.clear();

    if (status == ArsNovaUI::TerminalSession::Status::Ended) {
        bannerText = "The shell has ended.";
    }

    if (status == ArsNovaUI::TerminalSession::Status::Failed) {
        bannerText = "The shell could not start here; a sandboxed host may block terminals. The workspace is at " + workspacePath;
    }

    if (movedAway) {
        bannerText = "This patch's workspace moved to " + workspacePath + "; the shell is still in the old one.";
    }

    bannerButtons.setVisible(bannerText.isNotEmpty());

    resized();
    repaint();

    if (onShellActivityChanged != nullptr) {
        onShellActivityChanged(running);
    }
}

ArsNovaUI::PtySession::Launch ProjectTerminalPane::makeLaunch() const
{
    const char* const userShell = std::getenv("SHELL");

    const juce::String workspacePath = workspaceSync.directory.getFullPathName();

    ArsNovaUI::PtySession::Launch launch;

    launch.program          = defaultShell;
    launch.workingDirectory = workspacePath.toStdString();
    launch.arguments        = { loginFlag };
    launch.environment      = workspaceSync.environment();

    if (userShell != nullptr && userShell[0] != '\0') {
        launch.program = userShell;
    }

    launch.environment.push_back({ "TERM", terminalType });
    launch.environment.push_back({ "COLORTERM", colourSupport });

    return launch;
}
