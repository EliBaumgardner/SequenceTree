#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Editor/PluginEditor.h"
#include <ArsNovaUI/Buttons/IconButton.h>
#include "Support/ProcessorHarness.h"

#include <memory>

static ArsNovaUI::IconButton* findDialogButton(const juce::String& label)
{
    juce::Component* const panel = juce::ModalComponentManager::getInstance()->getModalComponent(0);

    REQUIRE(panel != nullptr);

    for (juce::Component* child : panel->getChildren()) {
        auto* const button = dynamic_cast<ArsNovaUI::IconButton*>(child);

        if (button != nullptr && button->state.text == label) {
            return button;
        }
    }

    return nullptr;
}

TEST_CASE("leaving a patch with unsaved changes asks first, and the dialog offers cancel, which closes it without leaving", "[editor][patch]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    auto* const treeEditor = dynamic_cast<SequenceTreeAudioProcessorEditor*>(editor.get());

    int leaveCount = 0;

    REQUIRE(treeEditor != nullptr);

    processor->document.unsavedChanges.setHasChanges(true);

    treeEditor->titleBar.patchControls.leavePatch([&leaveCount]() { ++leaveCount; });

    CHECK(leaveCount == 0);

    ArsNovaUI::IconButton* const cancelButton = findDialogButton("Cancel");

    REQUIRE(cancelButton != nullptr);

    cancelButton->onClick();

    CHECK(leaveCount == 0);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}
