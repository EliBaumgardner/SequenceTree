module SequenceTree.Processor;

double BlockClock::startBlock(double clockMs, double blockDurationMs, bool noteUnfinished) noexcept [[clang::nonblocking]]
{
    const double leadMs         = endMs - clockMs;
    const double catchUpStartMs = endMs - blockDurationMs * catchUpShare;

    const bool arrivedEarly           = clockMs < halfwayMs;
    const bool endsWithinReach        = leadMs > 0 && leadMs <= maximumLeadMs;
    const bool continuesPreviousBlock = endsWithinReach && (arrivedEarly || noteUnfinished);

    double blockStartMs = clockMs;

    if (continuesPreviousBlock) {
        blockStartMs = endMs;
    }

    if (continuesPreviousBlock && ! arrivedEarly) {
        blockStartMs = std::max(clockMs, catchUpStartMs);
    }

    halfwayMs = clockMs + blockDurationMs / 2;
    endMs     = blockStartMs + blockDurationMs;

    return blockStartMs;
}
