export module SequenceTree.Processor:DispatchContext;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

/*
    DispatchContext gives the playback schedulers a common graph, set of voices and timing for the
    current audio block. It also tells them whether to produce MIDI. The same scheduling decisions
    can then reconstruct a passage after a jump without sounding the skipped notes.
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
