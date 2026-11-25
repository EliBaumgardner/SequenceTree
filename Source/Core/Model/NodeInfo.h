#pragma once

/*
    The plain values that describe a node, shared by the document, playback and the editor: where it
    sits on the canvas, a MIDI note it plays, the kinds of node there are, which of its settings a
    node shows as its value, and the lowest and highest value each editable setting may take.

    The graph store reads and writes positions and notes through these types, and the editors and
    menus keep what the user types inside the limits.
*/

#include <iterator>

namespace NodeInfo
{

struct Position {
    int xPosition;
    int yPosition;
    int radius;
};

struct Note {
    int pitch;
    int velocity;
    int duration;
    int midiChannel = 1;
};

inline constexpr int defaultMidiPitch = 60;
inline constexpr int minimumMidiPitch = 0;
inline constexpr int maximumMidiPitch = 127;

inline constexpr int silentMidiVelocity  = 0;
inline constexpr int minimumMidiVelocity = 1;
inline constexpr int defaultMidiVelocity = 60;
inline constexpr int maximumMidiVelocity = 127;

inline constexpr int defaultNoteDurationMs = 1000;

inline constexpr int minimumMidiChannel = 1;
inline constexpr int maximumMidiChannel = 16;

inline constexpr int minimumProbability = 0;
inline constexpr int maximumProbability = 100;

inline constexpr int minimumCountLimit = 1;
inline constexpr int maximumCountLimit = 9999;

inline constexpr int minimumSubLoopLimit = 0;
inline constexpr int maximumSubLoopLimit = 9999;

inline constexpr int minimumRepeatValue = 1;
inline constexpr int maximumRepeatValue = 9999;

inline constexpr double minimumTraversalMultiplier = 0.1;

inline constexpr int minimumTraversalTranspose = -24;
inline constexpr int maximumTraversalTranspose =  24;

inline constexpr int minimumGlobalTranspose = -48;
inline constexpr int maximumGlobalTranspose =  48;

enum class Kind        { Root, Node, Alternative, TraversalFlag, Modulator, ModulatorRoot, AlternativeModulator, Encapsulator };
enum class DisplayMode {Pitch, Velocity, Duration, CountLimit, Channel, RepeatValue, Probability};

struct KindTraits
{
    bool playsNotes       = false;
    bool isModulator      = false;
    bool isAlternative    = false;
    bool isAdvanceable    = false;
    bool isModulatorChild = false;
    bool isAudibleChild   = false;
    bool isAudible        = false;
};

inline constexpr int kindCount = static_cast<int>(Kind::Encapsulator) + 1;

inline constexpr KindTraits kindTraits[] = {
    { .playsNotes = true, .isAdvanceable = true, .isAudibleChild = true, .isAudible = true },
    { .playsNotes = true, .isAdvanceable = true, .isAudibleChild = true, .isAudible = true },
    { .playsNotes = true, .isAlternative = true, .isAudible = true },
    { },
    { .isModulator = true, .isAdvanceable = true, .isModulatorChild = true, .isAudible = true },
    { .isModulator = true, .isModulatorChild = true },
    { .isModulator = true, .isAlternative = true, .isAudible = true },
    { .isAudible = true }
};

static_assert(std::size(kindTraits) == kindCount, "kindTraits holds one row for every NodeInfo::Kind");

}
