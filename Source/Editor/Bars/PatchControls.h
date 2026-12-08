#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

#include <functional>
#include <memory>

/*
    The controls for the patch, the file the plugin's state is saved in: its name, a menu of patches
    and a save button. A patch is written only when the user saves it, so the save button is enabled
    only while the patch has unsaved changes. Renaming the patch renames its file, adding a number
    if the name is taken. The menu lists recent patches and offers to open another, save as, or
    start a new one; leaving a patch with unsaved changes first asks whether to save, not save, or
    save as, and closing that prompt stays on the patch.

    Titlebar owns it. Loading and saving go through the processor, on the message thread.
*/

class SequenceTreeAudioProcessor;

class PatchControls : public juce::Component, private juce::ChangeListener
{
public:
    void configureComponents();

    PatchControls(SequenceTreeAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder);
    ~PatchControls() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int idealWidth(int height) const;

    void leavePatch(std::function<void()> proceed);

private:

    void showPatchMenu       ();
    void chooseFileToOpen    ();
    void createUntitledPatch ();

    bool savePatch(std::function<void()> proceed);

    void saveAs   (std::function<void()> proceed);
    void openPatch(const juce::File& chosen);
    void loadPatch(const juce::File& chosen);

    void renamePatch();
    void resetPatch ();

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

    std::unique_ptr<juce::FileChooser> fileChooser;
};
