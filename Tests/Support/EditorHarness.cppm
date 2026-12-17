module;

#include <array>
#include <cstddef>
#include <memory>

export module SequenceTree.EditorTestSupport:EditorHarness;

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Interface;
import SequenceTree.Processor;

/*
    Editor tests use EditorFormat to choose the plugin format and visibleWorldOrigin to place test
    nodes within the visible part of NodeCanvas. The drawEditor function renders the open editor
    into a juce::Image so the test can inspect the result.

    makeProcessor builds the processor the way a host does, as a SequenceTreePlugin with the given
    plugin format, so createEditor opens the full editor on it.
*/

export struct EditorFormat
{
    const char* name;

    juce::AudioProcessor::WrapperType wrapperType;
};

export constexpr int firstColumn  = 100;
export constexpr int secondColumn = 200;
export constexpr int firstRow     = 100;
export constexpr int secondRow    = 200;

export constexpr float visibleInset = 100.0f;

export extern const std::array<EditorFormat, 3> editorFormats;

export juce::Point<int> visibleWorldOrigin(const NodeCanvas& canvas);

export juce::Image drawEditor(juce::AudioProcessorEditor& editor);

export std::unique_ptr<SequenceTreeAudioProcessor> makeProcessor(juce::AudioProcessor::WrapperType wrapperType);
