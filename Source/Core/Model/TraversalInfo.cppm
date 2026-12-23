export module SequenceTree.Core:TraversalInfo;

import std;

/*
    TraversalInfo::Key identifies both a traversal and one running instance of that traversal. Two
    instances can follow different paths through the graph while using the same musical settings.

    TraversalState reads the shared tempo, pitch, velocity and MIDI channel from the document into
    TraversalInfo::Settings for playback and note previews.
*/

export namespace TraversalInfo
{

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

    int channel   = 1;
    int transpose = 0;
};

}
