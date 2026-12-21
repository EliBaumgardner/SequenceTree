#pragma once

import std;

#include <catch2/catch_approx.hpp>
#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

/*
    Catch2 is the test framework every test program is written in: TEST_CASE, SECTION, REQUIRE
    and CHECK, which are macros, the generators, Approx and the Session that JuceTestMain runs.
    The build compiles it once as a header unit, and a test file takes it with
    `import "Support/Catch2.h";`. The three test support modules are given it, so every test
    program that links one of them may import it.
*/
