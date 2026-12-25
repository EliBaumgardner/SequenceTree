export module SequenceTree.Core:OrnamentInfo;

import std;

/*
    OrnamentInfo describes a short phrase that replaces a single note during playback. Each step
    specifies a pitch offset, a percentage of the original velocity and a share of the available
    time. The same ornament can follow the melody as its pitch and rhythm change.
*/

export namespace OrnamentInfo
{

enum class NodeKind { Note, Host };

inline constexpr float pixelsPerRow = 50.0f;

inline constexpr int noHostId          = -1;
inline constexpr int firstFigureNodeId = 1;
inline constexpr int unlistedIndex     = std::numeric_limits<int>::max();

struct Step
{
    NodeKind kind;

    int offset;
    int velocityPercent;
    double durationWeight;
};
}
