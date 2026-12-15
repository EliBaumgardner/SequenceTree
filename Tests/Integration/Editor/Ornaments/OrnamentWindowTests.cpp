#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Editor/PluginEditor.h"
#include "Editor/Ornaments/OrnamentWindow.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Support/ProcessorHarness.h"

#include <memory>

TEST_CASE("the ornament window keeps undo and redo without forwarding edits to the main graph", "[editor][commands]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    EditorWorkspace& workspace = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    EditorCommandManager commandManager(*processor, workspace.titleBar, workspace.nodeCanvas, workspace.port, workspace.nodeController.selectionGestures);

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
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::del) == nullptr);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::copy) == nullptr);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::paste) == nullptr);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::selectAll) == nullptr);
}
