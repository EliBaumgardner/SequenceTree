#pragma once

#include <juce_core/juce_core.h>

/*
    The list of recently opened patch files, kept in a small text file in the app's support folder,
    so every instance of the plugin shares it. Recording a patch puts it first, drops files that no
    longer exist and keeps at most six; reading returns only the files still on disk.

    PluginDocument owns it; the patch menu lists it, and opening or saving a patch records it.
*/

class RecentPatches
{
public:

    [[nodiscard]] juce::Array<juce::File> files() const;

    void record(const juce::File& patchFile) const;

    static constexpr int maximumPatchCount = 6;

    juce::File listFile;
};
