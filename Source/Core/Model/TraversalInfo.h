#pragma once

#include <compare>

/*
    The plain values that name a traversal and set how it plays, shared by the document, the editor
    and playback: which traversal, and which of its instances, a node or arrow refers to, and the
    settings every instance of one traversal shares, with the range its tempo may take.

    TraversalState keeps the settings in the saved graph and copies them out for playback and for
    note preview.
*/

namespace TraversalInfo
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

    Key key;

    double tempoMultiplier = 1;

    int channel   = 1;
    int transpose = 0;

    double velocityMultiplier = 1.0;
};

}
