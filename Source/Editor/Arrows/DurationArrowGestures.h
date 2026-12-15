#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include "Arrow.h"
#include <ArsNovaUI/Canvas/CanvasHitTester.h>

/*
    Setting how long a note sounds by dragging its duration arrow. While Control is held over an
    arrow that leaves a note node, the duration arrow is shown over it; the arrow first hovered
    with Control held keeps the duration arrow until Control is released anywhere in the window or
    a Control click lands off every arrow, so moving over other arrows does not move it. A Control
    press on the duration arrow grabs it, and dragging moves its end along the arrow:
    the note's sounding length becomes that share of the arrow's timing, with no upper limit, and
    it snaps back to the whole arrow near the arrow's own end. Only the arrow's duration ratio
    changes, so the walk's timing, the arrow's length and its connections are left alone, and one
    drag is one undo step.

    NodeController owns it and routes Control moves and presses to it, the editor tells it when
    Control is lifted over any part of the window, and the view it shows is NodeCanvas's
    durationArrowView.
*/

class DurationArrowView;

class DurationArrowGestures
{
public:

    DurationArrowGestures(ArsNovaUI::CanvasHitTester& hitTester, DurationArrowView& view, juce::UndoManager& undoManager);

    void updateHover(juce::Point<float> cursor, bool controlHeld);
    void dragTo     (juce::Point<float> cursor);

    bool beginDrag(juce::Point<float> cursor);

    static constexpr double fullLengthSnap = 0.03;

private:

    static double ratioAt(const Arrow& arrow, juce::Point<float> cursor);

    ArsNovaUI::CanvasHitTester& hitTester;
    DurationArrowView&          view;
    juce::UndoManager&          undoManager;

    double grabOffset = 0.0;
};
