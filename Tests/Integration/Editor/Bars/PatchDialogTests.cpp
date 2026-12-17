#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>
#include <functional>
#include <memory>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;

static ArsNovaUI::IconButton* findDialogCloseButton()
{
    juce::Component* const panel = juce::ModalComponentManager::getInstance()->getModalComponent(0);

    REQUIRE(panel != nullptr);

    for (juce::Component* child : panel->getChildren()) {
        auto* const button = dynamic_cast<ArsNovaUI::IconButton*>(child);

        if (button != nullptr && button->getTooltip() == "Close") {
            return button;
        }
    }

    return nullptr;
}

TEST_CASE("leaving a patch with unsaved changes asks first, and closing the dialog leaves nothing behind and does not leave", "[editor][patch]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    auto* const treeEditor = dynamic_cast<SequenceTreeAudioProcessorEditor*>(editor.get());

    int leaveCount = 0;

    REQUIRE(treeEditor != nullptr);

    processor->document.unsavedChanges.setHasChanges(true);

    treeEditor->workspace.titleBar.patchControls.leavePatch([&leaveCount]() { ++leaveCount; });

    CHECK(leaveCount == 0);

    ArsNovaUI::IconButton* const closeButton = findDialogCloseButton();

    REQUIRE(closeButton != nullptr);

    closeButton->onClick();

    CHECK(leaveCount == 0);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}
