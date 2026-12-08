#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/WeightedPick.h"
#include "Support/TraversalShapes.h"
#include "Support/TraversalWalks.h"

TEST_CASE("a negative probability walks like a probability of 0, as a node traversal and as a modulator walk", "[traversal][parity][probability]")
{
    const int steps = 24;

    const GraphSnapshot::NodeMap negative = weightedShapeWith(-30, 50);
    const GraphSnapshot::NodeMap zero     = weightedShapeWith(0, 50);

    CHECK(walkPrimary(negative, 1, steps, NativeTraversalRule::instance()) == walkPrimary(zero, 1, steps, NativeTraversalRule::instance()));
    CHECK(walkModulator(mirrorAsModulators(negative), 1, steps) == walkModulator(mirrorAsModulators(zero), 1, steps));
}

TEST_CASE("a negative probability weighs the same as a probability of 0", "[traversal][probability]")
{
    constexpr int sharedCountLimit    = 1;
    constexpr int drawnValue          = 30;
    constexpr int negativeProbability = -30;
    constexpr int plainProbability    = 50;

    WeightedPick withNegative;
    WeightedPick withZero;

    withNegative.tally(sharedCountLimit, negativeProbability);
    withNegative.tally(sharedCountLimit, plainProbability);
    withZero.tally(sharedCountLimit, 0);
    withZero.tally(sharedCountLimit, plainProbability);

    REQUIRE(withNegative.draw(drawnValue));
    REQUIRE(withZero.draw(drawnValue));

    CHECK(withNegative.accepts(sharedCountLimit, negativeProbability) == withZero.accepts(sharedCountLimit, 0));
    CHECK(withNegative.accepts(sharedCountLimit, plainProbability) == withZero.accepts(sharedCountLimit, plainProbability));
}
