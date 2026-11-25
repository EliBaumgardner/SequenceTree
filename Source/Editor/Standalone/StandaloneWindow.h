#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <memory>

/*
    The standalone app's window: JUCE's standalone plugin window, except that its close button quits
    through StandaloneApp, so closing the window asks to save the patch just as quitting does.
*/

class StandaloneWindow : public juce::StandaloneFilterWindow
{
public:

    StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder);

    void closeButtonPressed() override;
};
