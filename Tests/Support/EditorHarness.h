#pragma once

#include "Editor/Canvas/NodeCanvas.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

/*
    What the editor tests share to open the plugin's editor and look at it: the plugin formats it
    is opened under, where on the visible canvas a test places its graph, and how the whole editor
    is drawn into an image that a test can inspect.

    Opening the editor is the costly, stateful part of the plugin, so a test creates it under the
    format it names, draws it, and destroys it explicitly rather than treating it as a passing
    object.
*/

struct EditorFormat
{
    const char* name;

    juce::AudioProcessor::WrapperType wrapperType;
};

constexpr int firstColumn  = 100;
constexpr int secondColumn = 200;
constexpr int firstRow     = 100;
constexpr int secondRow    = 200;

constexpr float visibleInset = 100.0f;

extern const std::array<EditorFormat, 3> editorFormats;

juce::Point<int> visibleWorldOrigin(const NodeCanvas& canvas);

juce::Image drawEditor(juce::AudioProcessorEditor& editor);
