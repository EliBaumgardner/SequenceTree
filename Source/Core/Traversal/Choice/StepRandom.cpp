module SequenceTree.Core;

void StepRandom::seed(NodeInfo::Id rootId, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]]
{
    const auto root     = static_cast<unsigned int>(std::to_underlying(rootId));
    const auto type     = static_cast<unsigned int>(traversalKey.typeId);
    const auto instance = static_cast<unsigned int>(traversalKey.instance);

    state = (root * rootMultiplier ^ type * typeMultiplier ^ instance * instanceMultiplier ^ seedOffset) | 1u;
}

void StepRandom::separateRun(int runId) noexcept [[clang::nonblocking]]
{
    const auto run = static_cast<unsigned int>(runId);

    state = (state ^ run * instanceMultiplier) | 1u;
}

void StepRandom::step() noexcept [[clang::nonblocking]]
{
    state ^= state << stepFirstShift;
    state ^= state >> stepSecondShift;
    state ^= state << stepThirdShift;
}

int StepRandom::stepDraw() const noexcept [[clang::nonblocking]]
{
    return static_cast<int>(state >> 1);
}

int StepRandom::drawFor(NodeInfo::Id nodeId, Draw draw) const noexcept [[clang::nonblocking]]
{
    const auto node = static_cast<unsigned int>(std::to_underlying(nodeId));
    const auto kind = static_cast<unsigned int>(std::to_underlying(draw)) + 1u;

    unsigned int mixed = state ^ node * rootMultiplier ^ kind * drawMultiplier;

    mixed ^= mixed >> mixOuterShift;
    mixed *= firstMixMultiplier;
    mixed ^= mixed >> mixInnerShift;
    mixed *= secondMixMultiplier;
    mixed ^= mixed >> mixOuterShift;

    return static_cast<int>(mixed >> 1);
}

bool StepRandom::occurs(NodeInfo::Id nodeId, Draw draw, int probability) const noexcept [[clang::nonblocking]]
{
    const int drawnPercent = drawFor(nodeId, draw) % NodeInfo::maximumProbability;

    return drawnPercent < probability;
}
