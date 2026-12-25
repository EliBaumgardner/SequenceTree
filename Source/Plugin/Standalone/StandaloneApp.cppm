export module SequenceTree.Standalone:StandaloneApp;

import "Libraries/JuceStandalone.h";
import :StandaloneWindow;
import std;

/*
    StandaloneApp runs SequenceTree without a host and decides which patch to reopen on launch. If
    the user quits without saving, it preserves the last saved version or clears the startup state
    for a patch that was never saved.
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

    void storeLastSavedState();

    static constexpr int modalCloseDelayMilliseconds = 100;

    static constexpr const char* filterStateKey = "filterState";

    juce::ApplicationProperties appProperties;

    std::unique_ptr<StandaloneWindow> mainWindow;
};
