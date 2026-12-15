
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Arrow.h"

/*
    The duration arrow drawn over a note's arrow while Control is held on it: a second arrow in a
    fixed dark grey, whatever the theme, that starts where the note's arrow starts and ends where
    the note stops sounding, short of the arrow's head when the note ends early and past it when
    the note rings over the next one. It takes its shape from the arrow it shows, so it covers
    that arrow exactly when the note lasts the whole arrow, and it sits above the arrows and nodes
    as its own component so a long duration is not cut off at the arrow's edge.

    NodeCanvas owns it, and DurationArrowGestures chooses which arrow it shows.
*/

class DurationArrowView : public juce::Component
{
public:

    DurationArrowView();

    void paint(juce::Graphics& graphics) override;

    void showFor(Arrow& target);

    juce::Component::SafePointer<Arrow> arrow;

    juce::Path durationPath;

    static constexpr float shaftThickness = 2.5f;
    static constexpr float headHalfWidth  = 5.25f;

    static constexpr juce::uint32 arrowArgb = 0xff282828;

    static constexpr int boundsPadding = 16;
};
