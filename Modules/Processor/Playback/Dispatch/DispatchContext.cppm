module;

#include <cstddef>
#include <cstdint>

export module SequenceTree.Processor:DispatchContext;

import SequenceTree.Core;
import SequenceTree.Libraries;

/*
    DispatchContext gives the playback schedulers the graph, running traversals, timing settings
    and MIDI destination for one audio block. Each call to PlaybackEngine::processBlock handles
    one such interval of audio.

    PlaybackEngine::blockContext supplies references to the data for that interval. NoteOutput
    distinguishes notes sent to the host from notes processed silently to reconstruct playback
    after a change in position.
*/

enum class NoteOutput { Heard, Discarded };

export struct DispatchContext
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
