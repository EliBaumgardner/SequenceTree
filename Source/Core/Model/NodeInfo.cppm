export module SequenceTree.Core:NodeInfo;

import std;

import :EnumArray;

/*
    NodeInfo defines the kinds of nodes in a SequenceTree graph and the musical values each node
    can carry. The editor and playback engine use the same distinctions. For example, an
    alternative note can supply the pitch a voice plays while the voice continues along the
    original note's path.
*/

export namespace NodeInfo
{

enum class Id : int {};

struct Position {
    int xPosition;
    int yPosition;
    int radius;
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
inline constexpr int defaultProbability = 100;
inline constexpr int maximumProbability = 100;

inline constexpr int minimumCountLimit = 1;
inline constexpr int defaultCountLimit = 1;
inline constexpr int maximumCountLimit = 9999;

inline constexpr int minimumTriggerLimit = 0;
inline constexpr int defaultTriggerLimit = 0;
inline constexpr int maximumTriggerLimit = 9999;

inline constexpr int minimumSwitchCountLimit = 0;
inline constexpr int defaultSwitchCountLimit = 0;
inline constexpr int initialSwitchCountLimit = 1;
inline constexpr int maximumSwitchCountLimit = 9999;

inline constexpr int minimumSubLoopLimit = 0;
inline constexpr int defaultSubLoopLimit = 0;
inline constexpr int initialSubLoopLimit = 1;
inline constexpr int maximumSubLoopLimit = 9999;

inline constexpr int noEncapsulatorId = -1;

inline constexpr int minimumRepeatValue = 1;
inline constexpr int defaultRepeatValue = 1;
inline constexpr int maximumRepeatValue = 9999;

struct Note {
    int pitch       = defaultMidiPitch;
    int velocity    = defaultMidiVelocity;
    int duration    = defaultNoteDurationMs;
    int midiChannel = minimumMidiChannel;
};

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

inline constexpr int kindCount = [] {
    const auto isKind = [](Kind kind) {
        switch (kind) {
            case Kind::Root:
            case Kind::Node:
            case Kind::Alternative:
            case Kind::TraversalFlag:
            case Kind::Modulator:
            case Kind::ModulatorRoot:
            case Kind::AlternativeModulator:
            case Kind::Encapsulator:
                return true;
        }

        return false;
    };

    int count = 0;

    while (isKind(static_cast<Kind>(count))) {
        ++count;
    }

    return count;
}();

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
