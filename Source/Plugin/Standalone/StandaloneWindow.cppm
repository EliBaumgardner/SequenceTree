export module SequenceTree.Standalone:StandaloneWindow;

import "Libraries/JuceStandalone.h";
import std;

/*
    StandaloneWindow hosts the SequenceTree plugin in the standalone application.
    StandaloneWindow::closeButtonPressed sends the close request to
    StandaloneApp::systemRequestedQuit so closing the window and quitting the application use the
    same prompt for unsaved edits.
*/

class StandaloneWindow : public juce::StandaloneFilterWindow
{
public:

    StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder);

    void closeButtonPressed() override;
};
