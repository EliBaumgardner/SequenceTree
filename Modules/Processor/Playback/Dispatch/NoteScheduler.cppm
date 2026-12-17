module;

#include <array>
#include <cstddef>
#include <span>
#include <utility>

export module SequenceTree.Processor:NoteScheduler;

import SequenceTree.Core;
import SequenceTree.Libraries;

import :DispatchContext;

/*
    NoteScheduler tracks sounding notes and writes MIDI note-on and note-off messages into the
    host's buffer. TraversalDispatcher schedules notes and EventManager asks NoteScheduler to
    finish each note when its time expires.

    A note can stop sounding before or after the traversal advances. NoteScheduler tracks the
    sounding voice separately in that case. A muted ornament step still consumes time so later
    steps start in the right place.

    NoteScheduler reserves room for outstanding note-off messages before allowing another note to
    sound. If a note cannot fit, playback can report the omission through AudioUIBridge.
*/

export struct NoteBudget;

export class NoteScheduler
{
public:

    enum class NoteRole;
    enum class NoteTrigger;
    struct ActiveNote;
    struct NoteTiming;
    struct NoteVoicing;

    explicit NoteScheduler(NoteBudget& budget);

    bool scheduleNote (const GraphSnapshot::Node& node, NoteRole role, NoteTrigger trigger, const NoteTiming& timing, const DispatchContext& context,
                       const NoteVoicing& voicing)  noexcept [[clang::nonblocking]];

    void continueOrnament (ActiveNote note, const GraphSnapshot::Node* node, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]];
    void sendNoteOn       (ActiveNote& note, const DispatchContext& context, int sample)                       noexcept [[clang::nonblocking]];
    void sendNoteOff      (ActiveNote& note, juce::MidiBuffer& midiMessages, int sample)                 noexcept [[clang::nonblocking]];

    void removeNote(int index)       noexcept [[clang::nonblocking]];
    void clear ()                    noexcept [[clang::nonblocking]];

    const ActiveNote* nextToExpire() noexcept [[clang::nonblocking]];

    ActiveNote expireNext(juce::MidiBuffer& midiMessages, int sample) noexcept [[clang::nonblocking]];

    static bool isNoteSounding(const ActiveNote& note)                noexcept [[clang::nonblocking]];
    static bool isNodeAudible (NodeInfo::Kind nodeType)               noexcept [[clang::nonblocking]];

    struct MidiEvent
    {
        int pitch       = 0;
        int velocity    = 0;
        int midiChannel = 1;

        double duration = 0.0;
    };

    enum class NoteRole    { Stepping, ChordVoice, Voice };
    enum class NoteTrigger { Step, Connection };
    enum class Sound       { Audible, Silent, SilentStep };

    struct NoteTiming
    {
        int runId    = -1;

        double duration        = 0.0;
        double sample          = 0.0;
        double tempoMultiplier = 1.0;
    };

    struct OrnamentProgress
    {
        int    step             = 0;
        int    basePitch        = 0;
        int    baseVelocity     = 0;

        double remainingSamples = 0.0;
    };

    struct ActiveNote
    {
        MidiEvent event;

        NoteRole  role          = NoteRole::Stepping;
        NodeInfo::Kind nodeType = NodeInfo::Kind::Node;

        int runId  = 0;
        int nodeId = 0;

        double remainingSamples = 0.0;

        bool isConnectionTrigger = false;
        bool sent                = false;

        Sound sound  = Sound::Audible;

        OrnamentProgress ornament;
    };

    struct NoteVoicing
    {
        int channel          = -1;
        int transpose        =  0;
        int pitchOverride    = -1;
        int velocityOverride = -1;

        double velocityMultiplier = 1.0;

        Sound  sound = Sound::Audible;
    };

    static constexpr int maxExpectedActiveNotes = 1024;

    BoundedList<ActiveNote> activeNotes { maxExpectedActiveNotes };

    NoteBudget& budget;

private:

    static void applyVoicing     (ActiveNote& note, const GraphSnapshot::Node& node, const NoteVoicing& voicing);
    static void startOrnamentStep(ActiveNote& note, std::span<const OrnamentInfo::Step> figure, double sample);

    static constexpr double velocityPercentScale = 100.0;

    static constexpr auto expiryOrder = [](const ActiveNote& note) noexcept [[clang::nonblocking]] {
        return std::pair { note.remainingSamples, note.role == NoteRole::Stepping };
    };

    std::size_t orderedNotes = 0;
};

export struct NoteBudget
{
    static constexpr int hostReserveBytes  = 2048;
    static constexpr int noteMessageBytes  = 3;
    static constexpr int eventHeaderBytes  = static_cast<int>(sizeof(juce::int32) + sizeof(juce::uint16));
    static constexpr int bytesPerNoteEvent = eventHeaderBytes + noteMessageBytes;

    std::array<std::array<int, NodeInfo::maximumMidiPitch + 1>, NodeInfo::maximumMidiChannel + 1> holders {};

    int sampleOffset  = 0;
    int blockBytes    = 0;
    int soundingNotes = 0;

    bool notesDropped   = false;
    bool eventsDeferred = false;
};
