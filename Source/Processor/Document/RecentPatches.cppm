export module SequenceTree.Processor:RecentPatches;

import "Libraries/JuceProcessor.h";

/*
    RecentPatches keeps the patch menu's list of recently opened or saved files.
    RecentPatches::record moves a file to the front of a list shared by plugin instances.
    RecentPatches::files omits paths that no longer exist.
*/

export class RecentPatches
{
public:

    [[nodiscard]] juce::Array<juce::File> files() const;

    void record(const juce::File& patchFile) const;

    static constexpr int maximumPatchCount = 6;

    juce::File listFile;
};
