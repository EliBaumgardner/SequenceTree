export module SequenceTree.Standalone:StandaloneWindow;

import "Libraries/JuceStandalone.h";
import std;

/*
    StandaloneWindow hosts the plugin editor when SequenceTree runs as an application. Closing the
    window follows the application's quit procedure so the user can save the patch or cancel
    before the window disappears. Its Options menu holds only the audio and MIDI settings. JUCE's
    own items for loading, saving and resetting the state are left out, because they replace the
    open patch without asking about unsaved changes.
*/

class StandaloneWindow : public juce::StandaloneFilterWindow
{
public:

    StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder);

    void closeButtonPressed()                     override;
    void buttonClicked     (juce::Button* button) override;
};
