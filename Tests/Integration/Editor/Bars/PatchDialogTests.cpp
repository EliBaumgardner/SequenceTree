import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("leaving a patch with unsaved changes asks first, and closing the dialog leaves nothing behind and does not leave", "[editor][patch]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    auto* const treeEditor = dynamic_cast<SequenceTreeAudioProcessorEditor*>(editor.get());

    int leaveCount = 0;

    REQUIRE(treeEditor != nullptr);

    processor->document.patchFiles.unsavedChanges.setHasChanges(true);

    treeEditor->workspace.patchControls.leavePatch([&leaveCount]() { ++leaveCount; });

    CHECK(leaveCount == 0);

    juce::Component* const dialog = juce::ModalComponentManager::getInstance()->getModalComponent(0);

    REQUIRE(dialog != nullptr);

    KitUI::IconButton* const closeButton = KitUI::findComponent<KitUI::IconButton>(*dialog, [](KitUI::IconButton& button) { return button.getTooltip() == "Close"; });

    REQUIRE(closeButton != nullptr);

    closeButton->onClick();

    CHECK(leaveCount == 0);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}
