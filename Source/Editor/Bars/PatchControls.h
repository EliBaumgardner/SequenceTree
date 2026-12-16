#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

#include <functional>
#include <memory>

/*
    PatchControls lets the user name, save and switch patches from Titlebar. A patch is a file
    containing the state of a SequenceTree document. SequenceTreeAudioProcessor performs the file
    operations.

    PatchControls::leavePatch checks for unsaved edits before switching documents. Dismissing the
    save prompt keeps the current patch open.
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
