export module SequenceTree.Core:StepRandom;

import std;

import :NodeInfo;
import :TraversalInfo;

/*
    StepRandom makes the random choices of one traversal. The root, the traversal and its instance
    determine the sequence, so the same patch plays the same way every time and a replay after a
    change in host position repeats the choices the listener heard.

    TraversalLogic moves StepRandom on once per step. StepRandom::stepDraw gives the number that
    chooses the next child and that a script reads as traversal.random. Every other choice made in
    the same step asks StepRandom::drawFor, which mixes in the node and the kind of choice.
    Without that, an alternative with a probability of 30 percent would depend on the draw that
    had just chosen its host.
*/

export class StepRandom
{
public:

    enum class Draw;

    void seed       (NodeInfo::Id rootId, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]];
    void separateRun(int runId)                                                   noexcept [[clang::nonblocking]];
    void step       ()                                                            noexcept [[clang::nonblocking]];

    [[nodiscard]] int stepDraw()                                const noexcept [[clang::nonblocking]];
    [[nodiscard]] int drawFor (NodeInfo::Id nodeId, Draw draw) const noexcept [[clang::nonblocking]];

    [[nodiscard]] bool occurs(NodeInfo::Id nodeId, Draw draw, int probability) const noexcept [[clang::nonblocking]];

    enum class Draw { Alternative, Modulator, TreeJump, CrossRoot, Flag };

private:

    static constexpr int stepFirstShift  = 13;
    static constexpr int stepSecondShift = 17;
    static constexpr int stepThirdShift  = 5;

    static constexpr int mixOuterShift = 16;
    static constexpr int mixInnerShift = 13;

    static constexpr unsigned int rootMultiplier     = 2654435761u;
    static constexpr unsigned int typeMultiplier     = 40503u;
    static constexpr unsigned int instanceMultiplier = 2246822519u;
    static constexpr unsigned int seedOffset         = 2463534242u;

    static constexpr unsigned int drawMultiplier      = 3266489917u;
    static constexpr unsigned int firstMixMultiplier  = 0x85EBCA6Bu;
    static constexpr unsigned int secondMixMultiplier = 0xC2B2AE35u;

    unsigned int state = 1;
};
