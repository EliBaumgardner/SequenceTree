export module SequenceTree.EditorTestSupport:EditorHarness;

import "JuceKit/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Processor;
import std;

/*
    EditorHarness lets tests create the plugin as a standalone app, VST3 or Audio Unit and capture
    what its editor draws. The tests can place notes relative to the visible canvas so the same
    graph stays in view after panning or zooming.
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
