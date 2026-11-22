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

    saveButton.icon    = &ArsNovaUI::IconLibrary::get().save;
    saveButton.onClick = [this]() { savePatch(nullptr); };
    saveButton.setTooltip("Save the patch");

    openButton.icon    = &ArsNovaUI::IconLibrary::get().chevronDown;
    openButton.onClick = [this]() { showPatchMenu(); };
    openButton.setTooltip("Open a saved patch");

    resetButton.icon    = &ArsNovaUI::IconLibrary::get().reload;
    resetButton.onClick = [this]() { confirmReset(); };
    resetButton.setTooltip("Reset the patch");

    addAndMakeVisible(nameEditor);
    addAndMakeVisible(saveButton);
    addAndMakeVisible(openButton);
    addAndMakeVisible(resetButton);

    saveButton.setEnabled(processor.document.unsavedChanges.hasChanges.load());

    processor.document.unsavedChanges.addChangeListener(this);
}

PatchControls::~PatchControls()
{
    processor.document.unsavedChanges.removeChangeListener(this);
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
    saveButton.setBounds(contentBounds.removeFromRight(buttonWidth));
    nameEditor.setBounds(contentBounds);
}

int PatchControls::idealWidth(int height) const
{
    const int inset       = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int buttonWidth = juce::roundToInt((height - inset * 2) * ArsNovaUI::Theme::buttonAspectRatio);

    const juce::String sampleName = "Untitled" + juce::String::repeatedString("0", nameExtraCharacterCount);

    const juce::Font nameFont = ArsNovaUI::CustomLookAndFeel::get(*this).font(nameEditor.fontStyle, nameEditor.fontHeight);

    const int nameWidth = juce::roundToInt(std::ceil(nameFont.getStringWidthFloat(sampleName)));

    return inset * 2 + nameWidth + buttonWidth * 3 + separatorGap;
}

void PatchControls::showPatchMenu()
{
    const PatchProperties         patchProperties(patch);
    const juce::String openPath = patchProperties.patchFile;

    const juce::File openFile(openPath);

    const int anchorHeight = getHeight() + menuGap;
    const juce::Rectangle<int> chevronColumn = openButton.getBounds().withY(0).withHeight(anchorHeight);

    ArsNovaUI::ContextMenu menu;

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
    menu.addItem("save as...",          ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { saveAs(nullptr); });
    menu.addItem("new patch",           ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { leavePatch([this]() { createUntitledPatch(); }); });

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

void PatchControls::createUntitledPatch()
{
    const juce::File untitledPatch = processor.document.claimUntitledPatch();

    const juce::String untitledName = untitledPatch.getFileNameWithoutExtension();
    const juce::String untitledPath = untitledPatch.getFullPathName();

    PatchProperties patchProperties(patch);

    patchProperties.patchName.setValue(untitledName, nullptr);
    patchProperties.patchFile.setValue(untitledPath, nullptr);

    resetPatch();
}

void PatchControls::leavePatch(std::function<void()> proceed)
{
    const PatchProperties patchProperties(patch);

    const juce::String patchName = patchProperties.patchName;

    const bool hasChanges = processor.document.unsavedChanges.hasChanges.load();

    const juce::Component::SafePointer<PatchControls> safeThis(this);

    ArsNovaUI::Dialog dialog;

    if (! hasChanges) {
        proceed();

        return;
    }

    dialog.title   = "Unsaved changes";
    dialog.message = "Save the changes to " + patchName + " before leaving it?";

    dialog.addButton("Save", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            safeThis->savePatch(proceed);
        }
    });

    dialog.addButton("Don't save", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            proceed();
        }
    });

    dialog.addButton("Save as", [safeThis, proceed]() {
        if (safeThis != nullptr) {
            safeThis->saveAs(proceed);
        }
    });

    dialog.show(*this);
}

void PatchControls::savePatch(std::function<void()> proceed)
{
    const bool saved = processor.savePatchFile();

    if (! saved) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save patch", "The patch file could not be written.");

        return;
    }

    if (proceed) {
        proceed();
    }
}

void PatchControls::saveAs(std::function<void()> proceed)
{
    const PatchProperties patchProperties(patch);

    const juce::String currentPath = patchProperties.patchFile;

    const juce::File currentFile(currentPath);

    const int chooserFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser = std::make_unique<juce::FileChooser>("Save patch as", currentFile, juce::String("*") + StateJson::patchExtension);

    fileChooser->launchAsync(chooserFlags, [this, proceed](const juce::FileChooser& chooser) {
        const juce::File chosen = chooser.getResult();

        if (chosen == juce::File()) {
            return;
        }

        const juce::File savedFile = chosen.withFileExtension(StateJson::patchExtension);

        const juce::String savedName = savedFile.getFileNameWithoutExtension();
        const juce::String savedPath = savedFile.getFullPathName();

        PatchProperties savedProperties(patch);

        savedProperties.patchName.setValue(savedName, nullptr);
        savedProperties.patchFile.setValue(savedPath, nullptr);

        savePatch(proceed);
    });
}

void PatchControls::openPatch(const juce::File& chosen)
{
    if (chosen == juce::File()) {
        return;
    }

    leavePatch([this, chosen]() { loadPatch(chosen); });
}

void PatchControls::loadPatch(const juce::File& chosen)
{
    juce::MemoryBlock incomingState;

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

    processor.document.recentPatches.record(chosen);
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
    const PatchProperties patchProperties(patch);

    const juce::String patchPath = patchProperties.patchFile;

    const juce::File patchFile(patchPath);

    processor.setStateInformation(nullptr, 0);

    for (juce::AudioProcessorParameter* parameter : processor.getParameters()) {
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }

    processor.document.unsavedChanges.setHasChanges(patchFile.existsAsFile());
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

void PatchControls::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const bool hasChanges = processor.document.unsavedChanges.hasChanges.load();

    saveButton.setEnabled(hasChanges);
}
