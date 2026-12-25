#pragma once

import std;

export import "JuceKit/JuceInterface.h";

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

/*
    JuceStandalone.h brings JUCE's plugin host and window into the standalone build. They let
    SequenceTree run without a separate music application while keeping standalone hosting
    dependencies out of the plugin builds.
*/
