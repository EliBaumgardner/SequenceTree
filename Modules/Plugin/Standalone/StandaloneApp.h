#pragma once

#include "Plugin/Standalone/StandaloneWindow.h"

#include <memory>

/*
    StandaloneApp runs SequenceTree without a plugin host. The application opens a
    StandaloneWindow for the processor and editor. StandaloneApp::systemRequestedQuit handles open
    dialogs and gives the user a chance to save an edited patch before the application exits.
*/

class StandaloneApp : public juce::JUCEApplication
{
public:

    StandaloneApp();

    const juce::String getApplicationName   () override;
    const juce::String getApplicationVersion() override;

    bool moreThanOneInstanceAllowed() override;

    void anotherInstanceStarted(const juce::String& commandLine) override;
    void initialise            (const juce::String& commandLine) override;
    void shutdown () override;
    void systemRequestedQuit () override;

private:

    static constexpr int modalCloseDelayMilliseconds = 100;

    juce::ApplicationProperties appProperties;

    std::unique_ptr<StandaloneWindow> mainWindow;
};
