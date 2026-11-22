#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

#include <functional>
#include <memory>

/*
    The controls for the patch, the saved state of the plugin kept in a file: an editor showing
    the patch's name, a save button, a button that opens the patch menu, and a button that resets
    the patch. The name and the file path are the PatchName and PatchFile properties of the patch
    tree.

    A patch is written to its file only when the user saves it; nothing saves it on its own. The
    save button calls the processor's savePatchFile and is enabled only while the document's
    UnsavedChanges says the patch has changes, which it follows as a ChangeListener. Editing the
    name renames the patch file on disk, adding a number if the new name is taken, and stores the
    name the file ended up with. The patch menu hangs below its button, right edges lined up, with
    the button drawn pressed while it is open. It lists the document's RecentPatches, the open one
    ticked, then "open from finder..." (a file dialog on the patch folder), "save as..." and
    "new patch". Opening a patch, starting a new one and picking from the menu all go through
    leavePatch: with no changes it goes on at once, with changes it asks to Save, Don't save or
    Save as. Save as is a file dialog that stores the chosen name and path in the patch, then
    saves; cancelling it leaves the patch where it was. Loading a patch uses the processor's
    setStateInformation and records the file in RecentPatches; a new patch gets a fresh Untitled
    file from PluginDocument::claimUntitledPatch, then resets. Resetting asks for confirmation,
    then loads an empty state and returns every parameter to its default, leaving the patch with
    changes when its file still holds the earlier state.

    Titlebar owns it and asks idealWidth how wide it needs to be. It acts on the processor from
    the message thread.
*/

class SequenceTreeAudioProcessor;

class PatchControls : public juce::Component, private juce::ChangeListener
{
public:

    PatchControls(SequenceTreeAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder);
    ~PatchControls() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int idealWidth(int height) const;

private:

    void showPatchMenu       ();
    void chooseFileToOpen    ();
    void createUntitledPatch ();

    void leavePatch(std::function<void()> proceed);
    void savePatch (std::function<void()> proceed);
    void saveAs    (std::function<void()> proceed);
    void openPatch (const juce::File& chosen);
    void loadPatch (const juce::File& chosen);

    void renamePatch ();
    void resetPatch  ();
    void confirmReset();

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    static constexpr int nameExtraCharacterCount = 5;
    static constexpr int separatorGap            = 7;
    static constexpr int menuGap                 = 2;

    static constexpr float separatorInsetRatio = 0.2f;

    SequenceTreeAudioProcessor& processor;

    juce::ValueTree       patch;
    juce::File            patchFolder;
    juce::UndoManager     nameUndoManager;

    ArsNovaUI::ValueEditor nameEditor;

    ArsNovaUI::IconButton saveButton;
    ArsNovaUI::IconButton openButton;
    ArsNovaUI::IconButton resetButton;

    std::unique_ptr<juce::FileChooser> fileChooser;
};
