#pragma once

import std;

export import "Libraries/JuceInterface.h";

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

/*
    JuceStandalone is what the standalone application's window takes from JUCE: everything in
    JuceInterface.h, which it imports, and juce_audio_utils with JUCE's StandaloneFilterWindow,
    the window and plugin holder StandaloneWindow builds on. Only the standalone application's own
    files, StandaloneApp and StandaloneWindow, are given it. The build compiles it once as a
    header unit, and a file takes it with `import "Libraries/JuceStandalone.h";`.
*/
