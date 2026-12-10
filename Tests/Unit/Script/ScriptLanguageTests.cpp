#include <catch2/catch_test_macros.hpp>

#include "Support/ScriptFixture.h"

#include <string>

static int runShortCircuit(const std::string& expression)
{
    return runFirstFunction("int hits;\n"
                            "int value() { int result = " + expression + "; return hits * 10 + result; }\n"
                            "int bump() { hits += 1; return 1; }");
}

TEST_CASE("a newline does not end a statement", "[script]")
{
    CHECK(runFirstFunction("int value() { int a =\n    2;\nreturn a; }") == 2);
}

TEST_CASE("child loops nest over any node's children", "[script]")
{
    CHECK(runFirstFunction("int value() {\n"
                           "    int seen = 0;\n"
                           "    for a in children { for b in current.children { seen += a.id * 10 + b.id; } }\n"
                           "    return seen;\n"
                           "}") == 22);
}

TEST_CASE("functions take parameters and return values", "[script]")
{
    CHECK(runFirstFunction("int value() { return twice(4) + twice(1); }\n"
                           "int twice(int amount) { return amount * 2; }") == 10);
}

TEST_CASE("while, break and continue steer a loop", "[script]")
{
    CHECK(runFirstFunction("int value() {\n"
                           "    int total = 0;\n"
                           "    int i = 0;\n"
                           "    while i < 10 {\n"
                           "        i += 1;\n"
                           "        if i % 2 == 0 { continue; }\n"
                           "        if i > 7 { break; }\n"
                           "        total += i;\n"
                           "    }\n"
                           "    return total;\n"
                           "}") == 16);
}

TEST_CASE("and binds tighter than or, and not applies to one operand", "[script]")
{
    CHECK(runFirstFunction("int value() { return (1 == 1 and not 0) + (0 or 0) * 10 + (not (2 < 1 or 1 > 2)) * 100; }")
          == 101);

    CHECK(runFirstFunction("int value() { return 1 or 0 and 0; }") == 1);
}

TEST_CASE("and skips its right side when the left is false, and or when the left is true", "[script]")
{
    CHECK(runShortCircuit("0 and bump()") == 0);
    CHECK(runShortCircuit("1 or bump()") == 1);
    CHECK(runShortCircuit("1 and bump()") == 11);
    CHECK(runShortCircuit("0 or bump()") == 11);
}

TEST_CASE("and and or give 1 or 0 whatever non-zero numbers they join", "[script]")
{
    CHECK(runFirstFunction("int value() { return 2 and 3; }") == 1);
    CHECK(runFirstFunction("int value() { return 0 or 0; }") == 0);
    CHECK(runFirstFunction("int value() { return 0.5 and 2; }") == 1);
    CHECK(runFirstFunction("int value() { return 0 or 7; }") == 1);
}

TEST_CASE("less-than, less-or-equal and not compare values known only when the script runs", "[script]")
{
    CHECK(runFirstFunction("int value() { double low = 3.5; double high = 4.5; return (low < low) + (low < high) * 10 + (high < low) * 100; }") == 10);
    CHECK(runFirstFunction("int value() { double low = 3.5; double high = 4.5; return (low <= low) + (low <= high) * 10 + (high <= low) * 100; }") == 11);
    CHECK(runFirstFunction("int value() { double zero = 0.0; double half = 0.5; return (not zero) + (not half) * 10; }") == 1);
    CHECK(runFirstFunction("int value() { int low = 3; int high = 4; return (low <= low) + (low <= high) * 10 + (high <= low) * 100; }") == 11);
}

TEST_CASE("arithmetic follows precedence and a zero divisor reads 0", "[script]")
{
    CHECK(runFirstFunction("int value() { return 2 + 3 * 4 - -1; }") == 15);
    CHECK(runFirstFunction("int value() { return 7 / 0 + 7 % 0 + 1; }") == 1);
    CHECK(runFirstFunction("int value() { return -(3 - 5); }") == 2);
}

TEST_CASE("a decimal stored in an int truncates toward zero, as C does", "[script]")
{
    CHECK(runFirstFunction("int value() { int x = 7 * 0.5; return x; }") == 3);
    CHECK(runFirstFunction("int value() { int x = -2.7; return x; }") == -2);
    CHECK(runFirstFunction("int value() { int x = 10; x += 0.9; return x; }") == 10);
    CHECK(runFirstFunction("int value() { int x = 10; x -= 0.5; return x; }") == 9);
    CHECK(runFirstFunction("int value() { double d = 1.5; int x = -d * 3; return x; }") == -4);
}

TEST_CASE("arguments and return values truncate into an int", "[script]")
{
    CHECK(runFirstFunction("int value() { return half(7); }\n"
                           "int half(int n) { return n * 0.5; }") == 3);

    CHECK(runFirstFunction("int value() { return identity(2.9); }\n"
                           "int identity(int n) { return n; }") == 2);
}

TEST_CASE("an int divided by an int stays whole until a decimal joins in", "[script]")
{
    CHECK(runFirstFunction("int value() { double d = 7 / 2; int x = d * 10; return x; }") == 30);
    CHECK(runFirstFunction("int value() { int x = 7 / 2.0 * 10; return x; }") == 35);
}

TEST_CASE("a float holds float precision and a double holds double precision", "[script]")
{
    CHECK(runFirstFunction("int value() { float f = 0.1; double d = 0.1; return f == d; }") == 0);
    CHECK(runFirstFunction("int value() { double d = 0.1; return d == 0.1; }") == 1);
    CHECK(runFirstFunction("int value() { float f = 16777216; f += 1; int x = f; return x; }") == 16777216);
    CHECK(runFirstFunction("int value() { double d = 16777216; d += 1; int x = d; return x; }") == 16777217);
}

TEST_CASE("true and false count as 1 and 0 in arithmetic", "[script]")
{
    CHECK(runFirstFunction("int value() { return true + 2; }") == 3);
    CHECK(runFirstFunction("int value() { return -true; }") == -1);
    CHECK(runFirstFunction("int value() { return false * 5 + 1; }") == 1);
}

TEST_CASE("a number stored in a bool is true whenever it is not zero", "[script]")
{
    CHECK(runFirstFunction("int value() { bool b = 3; return b; }") == 1);
    CHECK(runFirstFunction("int value() { bool b = 0; return b; }") == 0);
    CHECK(runFirstFunction("int value() { bool b = -0.5; return b; }") == 1);
    CHECK(runFirstFunction("int value() { bool b = false; b += 5; return b; }") == 1);
}

TEST_CASE("bool parameters and return values convert like a bool variable", "[script]")
{
    CHECK(runFirstFunction("int value() { return isSet(-4) + isSet(0) * 10 + flip(false) * 100; }\n"
                           "bool isSet(bool n) { return n; }\n"
                           "bool flip(bool b) { return not b; }") == 101);
}

TEST_CASE("let takes bool from a comparison, and int keeps the number", "[script]")
{
    CHECK(runFirstFunction("int value() { let x = 1 < 2; x = 7; return x; }") == 1);
    CHECK(runFirstFunction("int value() { int x = 1 < 2; x = 7; return x; }") == 7);
}

TEST_CASE("a decimal too large for an int stores as the largest int", "[script]")
{
    CHECK(runFirstFunction("int value() { int x = 100000.0 * 100000.0; return x; }") == 2147483647);
    CHECK(runFirstFunction("int value() { int x = -100000.0 * 100000.0; return x; }") == -2147483647 - 1);
}

TEST_CASE("a comment ends at a closing slash pair or at the end of the line", "[script]")
{
    CHECK(runFirstFunction("int value() { int a = 1; // closed // int b = 2;\n// return 9;\nreturn a + b; }") == 3);
}
