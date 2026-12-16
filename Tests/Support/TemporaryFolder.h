#pragma once

#include <juce_core/juce_core.h>

/*
    TemporaryFolder gives a test a unique directory for patch or ornament files. The directory
    belongs to the fixture and is removed with its contents when the fixture is destroyed.
    Concurrent tests can use the same file names without sharing files.
*/

struct TemporaryFolder
{
    ~TemporaryFolder();

    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("SequenceTreeTests-" + juce::Uuid().toString());
};
