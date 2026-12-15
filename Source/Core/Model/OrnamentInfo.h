#pragma once

/*
    An ornament as playback reads it: the steps a figure plays in place of the note it decorates,
    each one a note of the figure or the decorated note itself, with how far its pitch sits from
    that note, how loud it is as a share of the note's velocity, and its share of the note's length.
    A row of the figure canvas at 1x is one semitone, its own spacing rather than the graph's grid
    space.

    OrnamentFigure turns a saved figure into these steps, and NoteScheduler plays them.
*/

namespace OrnamentInfo
{

enum class NodeKind { Note, Host };

inline constexpr float pixelsPerRow = 50.0f;

struct Step
{
    NodeKind kind;

    int offset;
    int velocityPercent;
    double durationWeight;
};

}
