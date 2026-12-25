export module SequenceTree.Standalone:StandaloneWindow;

import "Libraries/JuceStandalone.h";
import std;

/*
    StandaloneWindow hosts the plugin editor when SequenceTree runs as an application. Closing the
    window follows the application's quit procedure so the user can save the patch or cancel
    before the window disappears.
*/

class StandaloneWindow : public juce::StandaloneFilterWindow
{
public:

    StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder);

    void closeButtonPressed() override;
};
