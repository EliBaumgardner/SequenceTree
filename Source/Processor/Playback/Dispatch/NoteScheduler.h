#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Core/BoundedList.h"
#include "Core/Model/GraphSnapshot.h"
#include "DispatchContext.h"
#include <array>
#include <cstddef>
#include <span>
#include <utility>

/*
    The list of notes that are sounding, and the sender of their MIDI: a note-on when a note starts
    and a note-off when its time runs out, which can be several blocks later. A note can be
    transposed, rescaled, overridden or silenced as it starts, and a note with an ornament plays the
    figure's steps in turn within its length. A note or an ornament step whose velocity comes to 0
    is muted: it keeps its time and sends no MIDI, and the figure's later steps still play.
    Modulators, flags, jumps and silent notes take up time but send no MIDI. A note that sounds for
    longer or shorter than its step is two notes: a silent one that keeps the walk's time and a
    voice that sounds for its own length and moves nothing on. Notes that end on the same sample
    end voices and chords before the step that moves the walk, so a repeated pitch is not cut off
    by the note before it. Room for the notes is reserved in advance, and a note past that limit is
    dropped. A block's MIDI must also fit the room the host reserves for it, so a note-on goes out
    only while that room still holds it and a note-off for every note already sounding; a note past
    that keeps its time but plays silently, and the block is marked so the editor can warn.

    TraversalDispatcher starts notes and EventManager ends them, on the audio thread.
*/

struct NoteBudget;

class NoteScheduler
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

struct NoteBudget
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
