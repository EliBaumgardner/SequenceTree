#pragma once

#include "Core/Traversal/TraversalPool.h"
#include "Core/Model/GraphSnapshot.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <cstdint>

/*
    The configuration for one block of playback, passed between the playback classes as one
    argument: which graph and traversals are played and which published version of the graph it
    is, where the MIDI is written and whether it is heard, the sample rate, tempo, transpose and
    velocity scale that decide how it sounds, and whether the host is rendering offline, when a
    block has no deadline to meet. It refers to that block's own data, so a new one is made every
    block - one for playback, one for note preview, and one for the silent catch-up after the host
    jumps.
*/

enum class NoteOutput { Heard, Discarded };

struct DispatchContext
{
    const GraphSnapshot::NodeMap& nodes;

    TraversalPool&    traversalMap;
    juce::MidiBuffer& midiMessages;

    double sampleRate      = 44100.0;
    double tempoMultiplier = 1.0;
    double velocityScale   = 1.0;

    int transpose = 0;

    NoteOutput output = NoteOutput::Heard;

    std::uint64_t graphGeneration = 0;

    bool renderedOffline = false;
};
