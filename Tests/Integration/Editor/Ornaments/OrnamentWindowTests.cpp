#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Editor/PluginEditor.h"
#include "Editor/Ornaments/OrnamentWindow.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Support/ProcessorHarness.h"

#include <memory>

TEST_CASE("a command the ornament window does not list falls through to the editor, and its undo and redo stay with the window", "[editor][commands]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    EditorCommandManager commandManager(*processor, sequenceTreeEditor.titleBar, sequenceTreeEditor.nodeCanvas, sequenceTreeEditor.port, sequenceTreeEditor.nodeController.selectionGestures);

    juce::ApplicationCommandTarget* const editorTarget = &commandManager;

    OrnamentWindow window(lookAndFeel, processor->document.ornamentLibraries, processor->document.publishedLibraries, processor->document.canvasSettings, processor->document.ornamentUndoManager,
                          commandManager);

    const juce::Point<int> windowSize = window.narrowestSize();

    window.setSize(windowSize.x, windowSize.y);
    window.addToDesktop(0);
    window.setVisible(true);
    window.grabKeyboardFocus();

    REQUIRE(juce::Component::getCurrentlyFocusedComponent() == &window);

    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::undo) == &window);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::redo) == &window);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::del) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::copy) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::paste) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::selectAll) == editorTarget);
}
