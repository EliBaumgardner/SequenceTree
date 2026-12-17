export module SequenceTree.Core:OrnamentInfo;

/*
    OrnamentInfo::Step describes one note in a sequence that replaces a decorated note during
    playback. Each step identifies the original note or a note in the ornament and expresses
    pitch, velocity and duration relative to the decorated note.

    OrnamentFigure converts the drawing into steps. NoteScheduler applies the steps to the note
    being played.
*/

export namespace OrnamentInfo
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
