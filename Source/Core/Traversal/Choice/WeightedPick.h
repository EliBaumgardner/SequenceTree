#pragma once

/*
    The weighted random choice that the built-in rule and the modulator walk both make. Only the
    candidates with the highest count limit take part; each weighs as much as its probability, and a
    random draw over the total, or over 100 when the weights add up to less, picks one, so weights
    under 100 leave a chance that nothing is picked. It is filled in two passes over the same
    candidates: one to total the weights, and one to find the candidate the draw landed on.
*/

struct WeightedPick
{
    void               tally  (int countLimit, int probability) noexcept [[clang::nonblocking]];
    [[nodiscard]] bool draw   (int randomValue)                 noexcept [[clang::nonblocking]];
    bool               accepts(int countLimit, int probability) noexcept [[clang::nonblocking]];

    int maxLimit      = 0;
    int totalWeight   = 0;
    int runningWeight = 0;
    int pick          = 0;
};
