#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

#include <memory>

/*
    The controls for the patch, the saved state of the plugin kept in a file: an editor showing
    the patch's name, a button that opens the patch menu, and a button that resets the patch.
    The name and the file path are the PatchName and PatchFile properties of the patch tree.

    Editing the name renames the patch file on disk, adding a number if the new name is taken, and
    stores the name the file ended up with. The patch menu hangs below its button, right edges
    lined up, with the button drawn pressed while it is open. Opening it saves the open patch and
    records it in the document's RecentPatches; it lists those patches, the open one ticked, then
    "open from finder..." (a file dialog on the patch folder) and "new patch". Opening a patch
    saves the open one with the processor's savePatchFile, which also records it, loads the chosen
    file with the processor's setStateInformation and records its name and path. A new patch saves
    the open one the same way, gives the patch a fresh Untitled file from
    PluginDocument::claimUntitledPatch, then resets. Resetting asks for confirmation, then loads
    an empty state and returns every parameter to its default.

    Titlebar owns it and asks idealWidth how wide it needs to be. It acts on the processor from
    the message thread.
*/

class SequenceTreeAudioProcessor;

class PatchControls : public juce::Component
{
public:

    PatchControls(SequenceTreeAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int idealWidth(int height) const;

private:

    void showPatchMenu ();
    void chooseFileToOpen ();
    void openPatch(const juce::File& chosen);
    void startNewPatch ();

    void renamePatch ();
    void resetPatch  ();
    void confirmReset();

    static constexpr int nameExtraCharacterCount = 5;
    static constexpr int separatorGap            = 7;
    static constexpr int menuGap                 = 2;

    static constexpr float separatorInsetRatio = 0.2f;

    SequenceTreeAudioProcessor& processor;

    juce::ValueTree       patch;
    juce::File            patchFolder;
    juce::UndoManager     nameUndoManager;

    ArsNovaUI::ValueEditor nameEditor;
    ArsNovaUI::IconButton  openButton;
    ArsNovaUI::IconButton  resetButton;

    std::unique_ptr<juce::FileChooser> fileChooser;
};
