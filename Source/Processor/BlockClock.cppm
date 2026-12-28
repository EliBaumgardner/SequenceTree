export module SequenceTree.Processor:BlockClock;

import std;

/*
    BlockClock decides when the notes of an audio block are due at the virtual MIDI port. A host
    hands blocks over unevenly: several at once, then a pause. A block that arrives less than half
    a block after the one before it starts where that one ends, so its notes keep their length. A
    later block starts when it arrives, except while a note still sounds: then it starts no
    earlier than a tenth of a block before the previous block ends, so the port closes its lead on
    the host a little with each block. The time is an argument, so a test needs no waiting.
*/

export class BlockClock
{
public:

    double startBlock(double clockMs, double blockDurationMs, bool noteUnfinished) noexcept [[clang::nonblocking]];

    static constexpr double maximumLeadMs = 1000.0;
    static constexpr double catchUpShare  = 0.1;

    double halfwayMs = 0.0;
    double endMs     = 0.0;
};
