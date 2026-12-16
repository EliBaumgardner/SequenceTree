#pragma once

#include "Editor/Canvas/NodeCanvas.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

/*
    Editor tests use EditorFormat to choose the plugin format and visibleWorldOrigin to place test
    nodes within the visible part of NodeCanvas. The drawEditor function renders the open editor
    into a juce::Image so the test can inspect the result.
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
