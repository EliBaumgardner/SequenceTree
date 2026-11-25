#pragma once

#include "StandaloneWindow.h"

#include <memory>

/*
    The application the standalone build runs, in place of JUCE's default one, so that quitting
    behaves like closing a document. It opens one window holding the plugin and keeps the app's
    settings. When the user quits it first closes any open dialog, then asks to save the patch if it
    has unsaved changes, and only then saves the plugin's state and quits.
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
