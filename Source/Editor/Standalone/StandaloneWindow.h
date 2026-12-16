#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <memory>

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
