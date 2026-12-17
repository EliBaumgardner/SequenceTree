export module SequenceTree.Core:WeightedPick;

/*
    WeightedPick selects a child for TraversalRule or a modulator for ModulatorWalk. Only
    candidates with the highest eligible count limit enter the draw. Each candidate's probability
    determines its share of the draw.

    If those probabilities add up to less than 100 percent, the remaining probability is the
    chance of selecting nothing.
*/

export struct WeightedPick
{
    void               tally  (int countLimit, int probability) noexcept [[clang::nonblocking]];
    [[nodiscard]] bool draw   (int randomValue)                 noexcept [[clang::nonblocking]];
    bool               accepts(int countLimit, int probability) noexcept [[clang::nonblocking]];

    int maxLimit      = 0;
    int totalWeight   = 0;
    int runningWeight = 0;
    int pick          = 0;
};
