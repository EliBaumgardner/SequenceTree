#pragma once

#include <juce_core/juce_core.h>

class RecentPatches
{
public:

    juce::Array<juce::File> files() const;

    void record(const juce::File& patchFile) const;

    static constexpr int maximumPatchCount = 6;

    juce::File listFile;
};
