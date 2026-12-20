module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";

juce::Array<juce::File> RecentPatches::files() const
{
    const juce::String storedList = listFile.loadFileAsString();

    juce::StringArray storedPaths;

    juce::Array<juce::File> existingFiles;

    storedPaths.addLines(storedList);

    for (const juce::String& storedPath : storedPaths) {
        const juce::File storedFile(storedPath);

        if (storedFile.existsAsFile()) {
            existingFiles.add(storedFile);
        }
    }

    return existingFiles;
}

void RecentPatches::record(const juce::File& patchFile) const
{
    const juce::String storedList = listFile.loadFileAsString();
    const juce::String patchPath  = patchFile.getFullPathName();

    juce::StringArray storedPaths;
    juce::StringArray keptPaths;

    storedPaths.addLines(storedList);

    keptPaths.add(patchPath);

    for (const juce::String& storedPath : storedPaths) {
        const juce::File storedFile(storedPath);

        const bool isKept = storedFile.existsAsFile() && storedPath != patchPath && keptPaths.size() < maximumPatchCount;

        if (isKept) {
            keptPaths.add(storedPath);
        }
    }

    const juce::String keptList = keptPaths.joinIntoString("\n");

    if (keptList == storedList) {
        return;
    }

    listFile.getParentDirectory().createDirectory();

    listFile.replaceWithText(keptList);
}
