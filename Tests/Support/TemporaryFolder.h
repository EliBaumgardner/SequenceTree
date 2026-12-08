#pragma once

#include <juce_core/juce_core.h>

/*
    A folder in the system's temporary directory that a test writes ornament libraries or patches
    into, made fresh for each test and deleted with everything in it when the test ends, so no test
    reads files another test left behind. Its name carries a fresh unique id, so tests run in
    parallel processes never claim the same folder.
*/

struct TemporaryFolder
{
    ~TemporaryFolder();

    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("SequenceTreeTests-" + juce::Uuid().toString());
};
