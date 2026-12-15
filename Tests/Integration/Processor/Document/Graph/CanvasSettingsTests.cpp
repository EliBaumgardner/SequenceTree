#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Processor/Document/Graph/ArrowBindingOps.h"
#include "Processor/Document/StateJson.h"
#include "Editor/Canvas/GraphDocument.h"
#include "Support/GraphBuilders.h"

TEST_CASE("the grid multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 1.5, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == 1.5);
}

TEST_CASE("an arrow type or binding outside its enum reads as the default", "[graph][canvas]")
{
    constexpr int outOfRangeType    = 9;
    constexpr int outOfRangeBinding = -4;

    const ArrowInfo::Settings defaults;

    juce::ValueTree arrow { "Arrow" };

    arrow.setProperty(ValueTreeIdentifiers::ArrowType,     outOfRangeType,    nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowXBinding, outOfRangeBinding, nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowYBinding, outOfRangeBinding, nullptr);

    const ArrowInfo::Settings read = ArrowBindingOps::getArrowInfo(arrow);

    CHECK(read.type == defaults.type);
    CHECK(read.xBinding == defaults.xBinding);
    CHECK(read.yBinding == defaults.yBinding);
}

TEST_CASE("the arrow binding multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, 125, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace, 7, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding,    durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding,    pitchBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXTarget,     durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYTarget,     pitchBinding, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 125);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace)) == 7);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXBinding)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYBinding)) == pitchBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXTarget)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYTarget)) == pitchBinding);
}

TEST_CASE("a new arrow takes the milliseconds and semitones per grid space the canvas settings hold when it is made", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;

    GraphDocument document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int> childPosition { 100, 0 };

    const juce::ModifierKeys noModifiers;

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, 125, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace, 7, nullptr);

    const int rootId = createRoot(processor.document.graphState, 0, 0);

    const juce::ValueTree child    = document.addChildNode(rootId, childPosition, noModifiers);
    const juce::ValueTree children = processor.document.graphState.getNode(rootId).getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);

    REQUIRE(child.isValid());

    const int childId = child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree arrow = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, childId);

    REQUIRE(arrow.isValid());

    CHECK(static_cast<int>(arrow.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 125);
    CHECK(static_cast<int>(arrow.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace)) == 7);
}

TEST_CASE("a new arrow takes the bindings the canvas settings hold, even from a parent whose other arrow was made under different bindings", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;

    GraphDocument document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int> firstChildPosition  { 100, 0 };
    const juce::Point<int> secondChildPosition { 200, 0 };

    const juce::ModifierKeys noModifiers;

    const int noBinding       = static_cast<int>(ArrowInfo::Binding::NoBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);
    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);
    const int rootId          = createRoot(processor.document.graphState, 0, 0);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, durationBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, noBinding, nullptr);

    const juce::ValueTree firstChild = document.addChildNode(rootId, firstChildPosition, noModifiers);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, noBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, pitchBinding, nullptr);

    const juce::ValueTree secondChild = document.addChildNode(rootId, secondChildPosition, noModifiers);
    const juce::ValueTree children    = processor.document.graphState.getNode(rootId).getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);

    REQUIRE(firstChild.isValid());
    REQUIRE(secondChild.isValid());

    const int firstChildId  = firstChild.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int secondChildId = secondChild.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree firstArrow  = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, firstChildId);
    const juce::ValueTree secondArrow = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, secondChildId);

    REQUIRE(firstArrow.isValid());
    REQUIRE(secondArrow.isValid());

    const ArrowInfo::Settings firstSettings  = ArrowBindingOps::getArrowInfo(firstArrow);
    const ArrowInfo::Settings secondSettings = ArrowBindingOps::getArrowInfo(secondArrow);

    CHECK(firstSettings.xBinding  == ArrowInfo::Binding::DurationBind);
    CHECK(firstSettings.yBinding  == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.xBinding == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.yBinding == ArrowInfo::Binding::PitchBind);
}
