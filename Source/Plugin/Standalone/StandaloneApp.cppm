export module SequenceTree.Standalone:StandaloneApp;

import "Libraries/JuceStandalone.h";
import :StandaloneWindow;
import std;

/*
    StandaloneApp runs SequenceTree without a plugin host. The application opens a
    StandaloneWindow for the processor and editor. StandaloneApp::systemRequestedQuit handles open
    dialogs and gives the user a chance to save an edited patch before the application exits.
    StandaloneApp::storeLastSavedState then stores the patch as last saved under JUCE's
    filterState key, which the next launch restores, so edits the user chose not to save are
    left out.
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
