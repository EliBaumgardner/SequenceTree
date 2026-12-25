export module SequenceTree.Core:WeightedPick;

/*
    WeightedPick resolves a branch choice among candidates tied for the highest qualifying count
    limit. If their probabilities total less than 100 percent, the remainder is the chance of
    choosing none. Above 100 percent the probabilities act as relative weights.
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
