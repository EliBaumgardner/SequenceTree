#include "PatchControls.h"
#include <ArsNovaUI/Theme/IconLibrary.h>
#include "Processor/Document/Schema/TypedProperties.h"
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Menus/Dialog.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Processor/PluginProcessor.h"
#include "Processor/Document/StateJson.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

PatchControls::PatchControls(SequenceTreeAudioProcessor& processor, juce::ValueTree patch, const juce::File& patchFolder)
    : processor  (processor),
      patch      (patch),
      patchFolder(patchFolder),
      nameEditor (nameUndoManager)
{
    configureComponents();

    addAndMakeVisible(nameEditor);
    addAndMakeVisible(saveButton);
    addAndMakeVisible(openButton);

    nameEditor.bindEditor(patch, ValueTreeIdentifiers::PatchName);
    saveButton.setEnabled(processor.document.unsavedChanges.hasChanges.load());

    processor.document.unsavedChanges.addChangeListener(this);
}

void PatchControls::configureComponents()
{
    nameEditor.setFormat(std::make_unique<ArsNovaUI::TextFormat>(ArsNovaUI::TextFormat::labelTextLength, ArsNovaUI::TextFormat::labelCharacters));
    nameEditor.setJustification(juce::Justification::centred);

    nameEditor.fontStyle = ArsNovaUI::Theme::FontStyle::Regular;
    openButton.icon      = &ArsNovaUI::IconLibrary::get().chevronDown;
    saveButton.icon      = &ArsNovaUI::IconLibrary::get().save;

    nameEditor.onEditFinished = [this]() { renamePatch(); };
    saveButton.onClick        = [this]() { savePatch(nullptr); };
    openButton.onClick        = [this]() { showPatchMenu(); };

    nameEditor.setTooltip("Rename the patch");
    saveButton.setTooltip("Save the patch");
    openButton.setTooltip("Open a saved patch");
}

PatchControls::~PatchControls()
{
    processor.document.unsavedChanges.removeChangeListener(this);
}

void PatchControls::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float separatorX     = saveButton.getX() - separatorGap * 0.5f - ArsNovaUI::Theme::borderThickness * 0.5f;
    const float separatorInset = saveButton.getHeight() * separatorInsetRatio;

    const auto separator = saveButton.getBounds().toFloat().reduced(0.0f, separatorInset).withX(separatorX).withWidth(ArsNovaUI::Theme::borderThickness);

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(separator);
}

void PatchControls::resized()
{
    const int contentInset = juce::roundToInt(getHeight() * ArsNovaUI::Theme::contentInsetRatio);

    auto contentBounds = getLocalBounds().reduced(contentInset);

    const int buttonWidth = juce::roundToInt(contentBounds.getHeight() * ArsNovaUI::Theme::buttonAspectRatio);

    saveButton.setBounds(contentBounds.removeFromRight(buttonWidth));

    contentBounds.removeFromRight(separatorGap);

    openButton.setBounds(contentBounds.removeFromRight(buttonWidth));
    nameEditor.setBounds(contentBounds);
}

int PatchControls::idealWidth(int height) const
{
    const int inset       = juce::roundToInt(height * ArsNovaUI::Theme::contentInsetRatio);
    const int buttonWidth = juce::roundToInt((height - inset * 2) * ArsNovaUI::Theme::buttonAspectRatio);

    const juce::String sampleName = "Untitled" + juce::String::repeatedString("0", nameExtraCharacterCount);
    const juce::Font   nameFont   = ArsNovaUI::CustomLookAndFeel::get(*this).font(nameEditor.fontStyle, nameEditor.fontHeight);

    const int nameWidth = juce::roundToInt(std::ceil(nameFont.getStringWidthFloat(sampleName)));

    return inset * 2 + nameWidth + buttonWidth * 2 + separatorGap;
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

bool PatchControls::savePatch(std::function<void()> proceed)
{
    const bool saved = processor.savePatchFile();

    if (! saved) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save patch", "The patch file could not be written.");

        return false;
    }

    if (proceed) {
        proceed();
    }

    return true;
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

        PatchProperties savedProperties(patch);

        const juce::String savedName    = savedFile.getFileNameWithoutExtension();
        const juce::String savedPath    = savedFile.getFullPathName();
        const juce::String previousName = savedProperties.patchName;
        const juce::String previousPath = savedProperties.patchFile;

        savedProperties.patchName.setValue(savedName, nullptr);
        savedProperties.patchFile.setValue(savedPath, nullptr);

        if (! savePatch(proceed)) {
            savedProperties.patchName.setValue(previousName, nullptr);
            savedProperties.patchFile.setValue(previousPath, nullptr);
        }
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

    juce::String loadError;

    if (! chosen.loadFileAsData(incomingState)) {
        return;
    }

    const int stateSize = static_cast<int>(incomingState.getSize());

    processor.setStateInformation(incomingState.getData(), stateSize);

    {
        const juce::ScopedLock lock(processor.restoreLock);

        loadError = processor.loadError;
    }

    if (loadError.isNotEmpty()) {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not open patch", loadError);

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

void PatchControls::changeListenerCallback(juce::ChangeBroadcaster*)
{
    const bool hasChanges = processor.document.unsavedChanges.hasChanges.load();

    saveButton.setEnabled(hasChanges);
}
