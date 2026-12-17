module;

#include "Core/TrustedNonblocking.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

NoteScheduler::NoteScheduler(NoteBudget& budget) : budget(budget)
{
}

bool NoteScheduler::scheduleNote(const GraphSnapshot::Node& node, NoteRole role, NoteTrigger trigger, const NoteTiming& timing, const DispatchContext& context,
                                 const NoteVoicing& voicing) noexcept [[clang::nonblocking]]
{
    const bool isConnectionTrigger = trigger == NoteTrigger::Connection;
    const bool isHeard             = context.output == NoteOutput::Heard;

    const double durationSamples = timing.duration / NodeInfo::millisecondsPerSecond * context.sampleRate / timing.tempoMultiplier;
    const double lengthInSamples = juce::jmax(1.0, durationSamples);

    const int noteOnSample = static_cast<int>(std::round(juce::jmax(0.0, timing.sample)));

    ActiveNote newNote;

    newNote.runId               = timing.runId;
    newNote.nodeId              = node.nodeID;
    newNote.role                = role;
    newNote.nodeType            = node.nodeType;
    newNote.sound               = voicing.sound;
    newNote.isConnectionTrigger = isConnectionTrigger;
    newNote.remainingSamples    = timing.sample + lengthInSamples;
    newNote.event.pitch         = GraphSnapshot::Note::fallbackValue;
    newNote.event.velocity      = GraphSnapshot::Note::fallbackValue;
    newNote.event.duration      = timing.duration;

    applyVoicing(newNote, node, voicing);

    if (!isConnectionTrigger && !node.ornament.empty()) {
        newNote.ornament = { 0, newNote.event.pitch, newNote.event.velocity, lengthInSamples };

        startOrnamentStep(newNote, node.ornament, timing.sample);
    }

    if (!activeNotes.push(newNote)) {
        if (isHeard) {
            budget.notesDropped = true;
        }

        return false;
    }

    if (isNoteSounding(newNote)) {
        ++budget.soundingNotes;
    }

    sendNoteOn(activeNotes.back(), context, noteOnSample);

    return true;
}

void NoteScheduler::continueOrnament(ActiveNote note, const GraphSnapshot::Node* node, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]]
{
    const int noteOnSample = static_cast<int>(std::round(juce::jmax(0.0, sample)));

    const bool isHeard = context.output == NoteOutput::Heard;

    std::span<const OrnamentInfo::Step> figure;

    if (node != nullptr) {
        figure = node->ornament;
    }

    ++note.ornament.step;

    if (note.sound == Sound::SilentStep) {
        note.sound = Sound::Audible;
    }

    startOrnamentStep(note, figure, sample);

    if (!activeNotes.push(note)) {
        if (isHeard) {
            budget.notesDropped = true;
        }

        return;
    }

    if (isNoteSounding(note)) {
        ++budget.soundingNotes;
    }

    sendNoteOn(activeNotes.back(), context, noteOnSample);
}

void NoteScheduler::sendNoteOn(ActiveNote& note, const DispatchContext& context, int sample) noexcept [[clang::nonblocking]]
{
    if (!isNoteSounding(note)) {
        return;
    }

    const juce::uint8 noteOnVelocity = static_cast<juce::uint8>(note.event.velocity);

    int& holders = budget.holders[note.event.midiChannel][note.event.pitch];

    const int retriggerBytes = static_cast<int>(holders > 0) * NoteBudget::bytesPerNoteEvent;
    const int bytesNeeded    = budget.blockBytes + retriggerBytes + NoteBudget::bytesPerNoteEvent * (budget.soundingNotes + 1);
    const int outputSample   = sample + budget.sampleOffset;

    const bool fitsInBlock = bytesNeeded <= NoteBudget::hostReserveBytes;
    const bool isHeard     = context.output == NoteOutput::Heard;
    const bool isMuted     = note.event.velocity <= NodeInfo::silentMidiVelocity;

    if (isMuted) {
        note.sound = Sound::SilentStep;
        --budget.soundingNotes;

        return;
    }

    if (!isHeard || note.sent) {
        return;
    }

    if (!fitsInBlock) {
        note.sound = Sound::Silent;
        --budget.soundingNotes;

        budget.notesDropped = true;

        return;
    }

    if (holders > 0) {
        TRUSTED_NONBLOCKING(const auto previous = juce::MidiMessage::noteOff(note.event.midiChannel, note.event.pitch));
        TRUSTED_NONBLOCKING(context.midiMessages.addEvent(previous, outputSample));
    }

    ++holders;

    note.sent = true;

    budget.blockBytes += retriggerBytes + NoteBudget::bytesPerNoteEvent;

    TRUSTED_NONBLOCKING(const juce::MidiMessage noteOn = juce::MidiMessage::noteOn(note.event.midiChannel, note.event.pitch, noteOnVelocity));
    TRUSTED_NONBLOCKING(context.midiMessages.addEvent(noteOn, outputSample));
}

void NoteScheduler::sendNoteOff(ActiveNote& note, juce::MidiBuffer& midiMessages, int sample) noexcept [[clang::nonblocking]]
{
    if (!note.sent) {
        return;
    }

    note.sent = false;

    if (--budget.holders[note.event.midiChannel][note.event.pitch] == 0) {
        const int outputSample = sample + budget.sampleOffset;

        budget.blockBytes += NoteBudget::bytesPerNoteEvent;

        TRUSTED_NONBLOCKING(const juce::MidiMessage noteOff = juce::MidiMessage::noteOff(note.event.midiChannel, note.event.pitch));
        TRUSTED_NONBLOCKING(midiMessages.addEvent(noteOff, outputSample));
    }
}

void NoteScheduler::removeNote(int index) noexcept [[clang::nonblocking]]
{
    if (isNoteSounding(activeNotes[index])) {
        --budget.soundingNotes;
    }

    activeNotes[index] = std::move(activeNotes.back());

    activeNotes.pop_back();

    orderedNotes = 0;
}

void NoteScheduler::clear() noexcept [[clang::nonblocking]]
{
    for (const ActiveNote& note : activeNotes) {
        if (isNoteSounding(note)) {
            --budget.soundingNotes;
        }
    }

    activeNotes.clear();

    orderedNotes = 0;
}

const NoteScheduler::ActiveNote* NoteScheduler::nextToExpire() noexcept [[clang::nonblocking]]
{
    while (orderedNotes < activeNotes.size()) {
        ++orderedNotes;

        const auto orderedEnd = activeNotes.begin() + static_cast<std::ptrdiff_t>(orderedNotes);

        std::ranges::push_heap(activeNotes.begin(), orderedEnd, std::ranges::greater {}, expiryOrder);
    }

    if (activeNotes.empty()) {
        return nullptr;
    }

    return &activeNotes.front();
}

NoteScheduler::ActiveNote NoteScheduler::expireNext(juce::MidiBuffer& midiMessages, int sample) noexcept [[clang::nonblocking]]
{
    sendNoteOff(activeNotes.front(), midiMessages, sample);

    std::ranges::pop_heap(activeNotes, std::ranges::greater {}, expiryOrder);

    const ActiveNote expiredNote = activeNotes.back();

    activeNotes.pop_back();

    --orderedNotes;

    if (isNoteSounding(expiredNote)) {
        --budget.soundingNotes;
    }

    return expiredNote;
}

bool NoteScheduler::isNoteSounding(const ActiveNote& note) noexcept [[clang::nonblocking]]
{
    return isNodeAudible(note.nodeType) && !note.isConnectionTrigger && note.sound == Sound::Audible;
}

bool NoteScheduler::isNodeAudible(NodeInfo::Kind nodeType) noexcept [[clang::nonblocking]]
{
    return NodeInfo::kindTraits[nodeType].isAudible;
}

void NoteScheduler::applyVoicing(ActiveNote& note, const GraphSnapshot::Node& node, const NoteVoicing& voicing)
{
    const bool takesVoicing = !note.isConnectionTrigger;
    const bool hasNoteData  = takesVoicing && !node.notes.empty();

    if (hasNoteData) {
        const GraphSnapshot::Note& noteData = node.notes[0];

        note.event.pitch       = noteData.pitch;
        note.event.velocity    = noteData.velocity;
        note.event.midiChannel = juce::jlimit(NodeInfo::minimumMidiChannel, NodeInfo::maximumMidiChannel, noteData.midiChannel);
    }

    if (takesVoicing && voicing.pitchOverride >= 0) {
        note.event.pitch = voicing.pitchOverride;
    }

    if (takesVoicing && voicing.velocityOverride >= 0) {
        note.event.velocity = voicing.velocityOverride;
    }

    if (voicing.channel >= 1) {
        note.event.midiChannel = juce::jlimit(NodeInfo::minimumMidiChannel, NodeInfo::maximumMidiChannel, voicing.channel);
    }

    const int boundedPitch    = juce::jlimit(NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch, note.event.pitch);
    const int transposedPitch = boundedPitch + voicing.transpose;

    note.event.pitch    = juce::jlimit(NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch, transposedPitch);
    note.event.velocity = juce::jlimit(NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity, note.event.velocity);

    if (voicing.velocityMultiplier != 1.0) {
        const int scaledVelocity = juce::roundToInt(note.event.velocity * voicing.velocityMultiplier);

        int lowestVelocity = NodeInfo::silentMidiVelocity;

        if (note.event.velocity > 0 && voicing.velocityMultiplier > 0.0) {
            lowestVelocity = NodeInfo::minimumMidiVelocity;
        }

        note.event.velocity = juce::jlimit(lowestVelocity, NodeInfo::maximumMidiVelocity, scaledVelocity);
    }
}

void NoteScheduler::startOrnamentStep(ActiveNote& note, std::span<const OrnamentInfo::Step> figure, double sample)
{
    OrnamentProgress& progress = note.ornament;

    double stepSamples = progress.remainingSamples;

    double remainingWeight = 0.0;

    note.event.pitch    = progress.basePitch;
    note.event.velocity = progress.baseVelocity;

    if (progress.step < static_cast<int>(figure.size())) {
        const std::size_t stepIndex = static_cast<std::size_t>(progress.step);

        const OrnamentInfo::Step& step = figure[stepIndex];

        const int steppedPitch    = progress.basePitch + step.offset;
        const int steppedVelocity = juce::roundToInt(progress.baseVelocity * step.velocityPercent / velocityPercentScale);

        note.event.pitch    = juce::jlimit(NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch, steppedPitch);
        note.event.velocity = juce::jlimit(NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity, steppedVelocity);

        for (const OrnamentInfo::Step& remainingStep : figure.subspan(stepIndex)) {
            remainingWeight += remainingStep.durationWeight;
        }

        if (progress.step + 1 < static_cast<int>(figure.size())) {
            stepSamples = progress.remainingSamples * step.durationWeight / remainingWeight;
        }
    }

    note.remainingSamples      = sample + stepSamples;
    progress.remainingSamples -= stepSamples;
}
