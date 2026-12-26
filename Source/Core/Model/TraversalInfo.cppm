export module SequenceTree.Core:TraversalInfo;

import std;

import :NodeInfo;

/*
    TraversalInfo identifies a voice following a path through the graph and describes how it plays
    the notes it encounters. Voices with the same number share musical settings such as tempo and
    transposition. A letter distinguishes individual voices so a flag can stop 3a and leave 3b
    playing.
*/

export namespace TraversalInfo
{

inline constexpr int noActiveRuleId = -1;

inline constexpr const char* defaultColour = "ffffffff";

struct Key {

    static constexpr int maxInstances = 26;

    int typeId   = 0;
    int instance = 0;

    auto operator<=>(const Key&) const = default;
};

struct Settings {

    static constexpr double minimumTempoMultiplier = 0.01;
    static constexpr double maximumTempoMultiplier = 100.0;

    static constexpr double minimumEditableTempoMultiplier = 0.1;

    static constexpr double minimumVelocityMultiplier = 0.0;
    static constexpr double maximumVelocityMultiplier = 1.0;

    static constexpr int minimumTranspose = -24;
    static constexpr int maximumTranspose =  24;

    Key key;

    double tempoMultiplier    = 1;
    double velocityMultiplier = 1.0;

    int channel   = NodeInfo::minimumMidiChannel;
    int transpose = 0;
};
}
