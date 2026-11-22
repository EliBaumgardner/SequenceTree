#include "PatchControls.h"
#include <ArsNovaUI/Theme/IconLibrary.h>
#include "Processor/Document/TypedProperties.h"
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Menus/Dialog.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Processor/PluginProcessor.h"
#include "Processor/Document/StateJson.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

PatchControls::PatchControls(SequenceTreeAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder)
    : processor  (processor),
      patch      (patch),
      patchFolder(patchFolder),
      nameEditor (nameUndoManager)
{
    nameEditor.fontStyle      = ArsNovaUI::Theme::FontStyle::Regular;
    nameEditor.onEditFinished = [this]() { renamePatch(); };
    nameEditor.setFormat(std::make_unique<ArsNovaUI::TextFormat>(ArsNovaUI::TextFormat::labelTextLength, ArsNovaUI::TextFormat::labelCharacters));
    nameEditor.setJustification(juce::Justification::centred);
    nameEditor.bindEditor(patch, ValueTreeIdentifiers::PatchName);
    nameEditor.setTooltip("Rename the patch");

    openButton.icon    = &ArsNovaUI::IconLibrary::get().chevronDown;
    openButton.onClick = [this]() { showPatchMenu(); };
    openButton.setTooltip("Open a saved patch");

    resetButton.icon    = &ArsNovaUI::IconLibrary::get().reload;
    resetButton.onClick = [this]() { confirmReset(); };
    resetButton.setTooltip("Reset the patch");

    addAndMakeVisible(nameEditor);
    addAndMakeVisible(openButton);
    addAndMakeVisible(resetButton);
}

void PatchControls::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float separatorX     = resetButton.getX() - separatorGap * 0.5f - ArsNovaUI::Theme::borderThickness * 0.5f;
    const float separatorInset = resetButton.getHeight() * separatorInsetRatio;

    const auto separator = resetButton.getBounds().toFloat().reduced(0.0f, separatorInset).withX(separatorX).withWidth(ArsNovaUI::Theme::borderThickness);

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(separator);
}

void PatchControls::resized()
{
    const int contentInset = juce::roundToInt(getHeight() * ArsNovaUI::Theme::contentInsetRatio);

    auto contentBounds = getLocalBounds().reduced(contentInset);

    const int buttonWidth = juce::roundToInt(contentBounds.getHeight() * ArsNovaUI::Theme::buttonAspectRatio);

    resetButton.setBounds(contentBounds.removeFromRight(buttonWidth));
    contentBounds.removeFromRight(separatorGap);

    openButton.setBounds(contentBounds.removeFromRight(buttonWidth));

    nameEditor.setBounds(contentBounds);
}

int PatchControls::idealWidth(int height) const
{
    const int inset       = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int buttonWidth = juce::roundToInt((height - inset * 2) * ArsNovaUI::Theme::buttonAspectRatio);

    const juce::String sampleName = "Untitled" + juce::String::repeatedString("0", nameExtraCharacterCount);

    const juce::Font nameFont = ArsNovaUI::CustomLookAndFeel::get(*this).font(nameEditor.fontStyle, nameEditor.fontHeight);

    const int nameWidth = juce::roundToInt(std::ceil(nameFont.getStringWidthFloat(sampleName)));

    return inset * 2 + nameWidth + buttonWidth * 2 + separatorGap;
}

void PatchControls::showPatchMenu()
{
    const PatchProperties         patchProperties(patch);
    const juce::String openPath = patchProperties.patchFile;

    const juce::File openFile(openPath);

    const int anchorHeight = getHeight() + menuGap;
    const juce::Rectangle<int> chevronColumn = openButton.getBounds().withY(0).withHeight(anchorHeight);

    juce::MemoryBlock openState;

    ArsNovaUI::ContextMenu menu;

    processor.getStateInformation(openState);

    if (openFile.existsAsFile()) {
        processor.document.recentPatches.record(openFile);
    }

    const juce::Array<juce::File> recentFiles = processor.document.recentPatches.files();

    for (const juce::File& recentFile : recentFiles) {
        const juce::String recentName = recentFile.getFileNameWithoutExtension();

        const bool isOpen = recentFile == openFile;

        menu.addItem(recentName, ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, recentFile]() { openPatch(recentFile); }, true, isOpen);
    }

    if (! recentFiles.isEmpty()) {
        menu.addSeparator();
    }

    menu.addItem("open from finder...", ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { chooseFileToOpen(); });
    menu.addItem("new patch",           ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { startNewPatch(); });

    menu.placement = ArsNovaUI::ContextMenu::Placement::BelowAnchorRightAligned;
    menu.anchor    = chevronColumn;

    menu.onDismissed = [this]() {
        openButton.state.isDown = false;

        openButton.repaint();
    };

    openButton.state.isDown = true;

    openButton.repaint();

    menu.show(*this);
}

void PatchControls::chooseFileToOpen()
{
    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser = std::make_unique<juce::FileChooser>("Open patch", patchFolder, juce::String("*") + StateJson::patchExtension);

    fileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser) {
        const juce::File chosen = chooser.getResult();

        openPatch(chosen);
    });
}

void PatchControls::openPatch(const juce::File& chosen)
{
    juce::MemoryBlock incomingState;

    if (chosen == juce::File()) {
        return;
    }

    processor.savePatchFile();

    if (! chosen.loadFileAsData(incomingState)) {
        return;
    }

    const int stateSize = static_cast<int>(incomingState.getSize());

    processor.setStateInformation(incomingState.getData(), stateSize);

    if (processor.loadError.isNotEmpty()) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not open patch", processor.loadError);

        return;
    }

    PatchProperties patchProperties(patch);

    const juce::String chosenName = chosen.getFileNameWithoutExtension();
    const juce::String chosenPath = chosen.getFullPathName();

    patchProperties.patchName.setValue(chosenName, nullptr);
    patchProperties.patchFile.setValue(chosenPath, nullptr);
}

void PatchControls::startNewPatch()
{
    const juce::File untitledPatch = processor.document.claimUntitledPatch();

    const juce::String untitledName = untitledPatch.getFileNameWithoutExtension();
    const juce::String untitledPath = untitledPatch.getFullPathName();

    PatchProperties patchProperties(patch);

    processor.savePatchFile();

    patchProperties.patchName.setValue(untitledName, nullptr);
    patchProperties.patchFile.setValue(untitledPath, nullptr);

    resetPatch();
}

void PatchControls::renamePatch()
{
    PatchProperties patchProperties(patch);

    const juce::String currentPath = patchProperties.patchFile;
    const juce::String requested   = patchProperties.patchName;

    const juce::File current = juce::File(currentPath);

    juce::File renamed = current.getSiblingFile(requested + StateJson::patchExtension);

    if (requested.isEmpty()) {
        renamed = current;
    }
    else if (renamed.exists() && renamed != current) {
        renamed = current.getParentDirectory().getNonexistentChildFile(requested, StateJson::patchExtension, true);
    }

    if (current.existsAsFile() && ! current.moveFileTo(renamed)) {
        renamed = current;
    }

    const juce::String renamedName = renamed.getFileNameWithoutExtension();
    const juce::String renamedPath = renamed.getFullPathName();

    patchProperties.patchName.setValue(renamedName, nullptr);
    patchProperties.patchFile.setValue(renamedPath, nullptr);
}

void PatchControls::resetPatch()
{
    processor.setStateInformation(nullptr, 0);

    for (juce::AudioProcessorParameter* parameter : processor.getParameters()) {
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }
}

void PatchControls::confirmReset()
{
    const PatchProperties patchProperties(patch);

    const juce::String patchName = patchProperties.patchName;

    ArsNovaUI::Dialog dialog;

    dialog.title   = "Reset patch";
    dialog.message = "Clear " + patchName + " back to an empty patch?";

    dialog.addButton("Reset", [safeThis = juce::Component::SafePointer<PatchControls>(this)]() {
        if (safeThis != nullptr) {
            safeThis->resetPatch();
        }
    });

    dialog.addButton("Cancel", nullptr);
    dialog.show(*this);
}
