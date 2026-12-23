export module SequenceTree.Core:NodeInfo;

import std;

import :EnumArray;

/*
    NodeInfo defines the positions, notes and node kinds shared by the graph editor and playback.
    GraphState uses these types to read and write the saved graph. The limits in NodeInfo give the
    editor and playback a common range for each editable value, and millisecondsPerSecond lets
    playback and MIDI output turn note durations in milliseconds into sample counts and back.
*/

export namespace NodeInfo
{

enum class Id : int {};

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

inline constexpr int minimumModulatorOffset = -48;
inline constexpr int maximumModulatorOffset =  48;

inline constexpr int silentMidiVelocity  = 0;
inline constexpr int minimumMidiVelocity = 1;
inline constexpr int defaultMidiVelocity = 60;
inline constexpr int maximumMidiVelocity = 127;

inline constexpr int defaultNoteDurationMs = 1000;

inline constexpr double maximumDurationMs     = 3600000.0;
inline constexpr double millisecondsPerSecond = 1000.0;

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

enum class Kind        { Root, Node, Alternative, TraversalFlag, Modulator, ModulatorRoot, AlternativeModulator, Encapsulator };

struct KindTraits
{
    bool playsNotes = false;

    bool isModulator      = false;
    bool isModulatorChild = false;

    bool isAlternative = false;
    bool isAdvanceable = false;

    bool isAudible      = false;
    bool isAudibleChild = false;
};

inline constexpr int kindCount = static_cast<int>(Kind::Encapsulator) + 1;

inline constexpr auto kindTraits = [] {
    constexpr auto rows = std::to_array<KindTraits>({
        { .playsNotes = true, .isAdvanceable = true, .isAudible = true, .isAudibleChild = true },
        { .playsNotes = true, .isAdvanceable = true, .isAudible = true, .isAudibleChild = true },
        { .playsNotes = true, .isAlternative = true, .isAudible = true },
        { },
        { .isModulator = true, .isModulatorChild = true, .isAdvanceable = true, .isAudible = true },
        { .isModulator = true, .isModulatorChild = true },
        { .isModulator = true, .isAlternative = true, .isAudible = true },
        { .isAudible = true }
    });

    static_assert(rows.size() == kindCount, "kindTraits holds one row for every NodeInfo::Kind");

    return EnumArray<Kind, KindTraits, rows.size()> { rows };
}();

}
