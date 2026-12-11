#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptCompiler.h"
#include "Core/Script/ScriptTextFormat.h"

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>

TEST_CASE("the lock-free formatter writes what the C library writes, for every format Luau uses", "[script][format]")
{
    const std::size_t byteCount = 123456;
    const double      third     = 1.0 / 3.0;

    std::array<char, 256> expected {};
    std::array<char, 256> written {};

    const auto compare = [&expected, &written] (const char* format, auto value) {
        const int expectedLength = std::snprintf(expected.data(), expected.size(), format, value);
        const int writtenLength  = sequenceTreePrint(written.data(), written.size(), format, value);

        INFO(format);

        CHECK(std::string(written.data()) == std::string(expected.data()));
        CHECK(writtenLength == expectedLength);
    };

    compare("%d", -42);
    compare("[%5d]", 7);
    compare("[%-5d]", 7);
    compare("[%05d]", -7);
    compare("%+d", 3);
    compare("% d", 3);
    compare("%.3d", 5);
    compare("%lld", -9223372036854775807LL);
    compare("%llu", 18446744073709551615ULL);
    compare("%llx", 18446744073709551615ULL);
    compare("%llX", 18446744073709551615ULL);
    compare("%llo", 18446744073709551615ULL);
    compare("%#x", 255u);
    compare("%#o", 255u);
    compare("%zu", byteCount);
    compare("%016llx", 0xbeefULL);
    compare("%c", 'Q');
    compare("[%s]", "text");
    compare("[%10s]", "text");
    compare("[%-10s]", "text");
    compare("[%.2s]", "text");
    compare("%f", 3.14159);
    compare("%.2f", 2.5);
    compare("[%10.3f]", 2.5);
    compare("[%-10.1f]", 2.5);
    compare("%e", 12345.678);
    compare("%E", 12345.678);
    compare("%g", 0.0000123);
    compare("%G", 0.0000123);
    compare("%.14g", third);
    compare("%g", 1e20);
    compare("%f", -0.0);
    compare("%a", 1.5);
    compare("%5.1f%%", 99.44);
}

TEST_CASE("the formatter never writes past its buffer and always ends the text", "[script][format]")
{
    std::array<char, 8> buffer {};

    buffer.fill('#');

    const int length = sequenceTreePrint(buffer.data(), 6, "%s and %d", "abc", 12345);

    CHECK(length == 13);
    CHECK(std::string(buffer.data()) == "abc a");
    CHECK(buffer[6] == '#');
}

TEST_CASE("Luau's own messages and string.format come out through the formatter", "[script][format]")
{
    const ScriptCompileResult result = compileTraversalScript(
        "assert(string.format('%5.2f|%d|%s', 3.14159, 42, 'x') == ' 3.14|42|x')\n"
        "local ok, message = pcall(function() local missing = nil; return missing.pitch end)\n"
        "assert(not ok and string.find(message, 'attempt to index nil with', 1, true))\n"
        "return {}\n");

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        UNSCOPED_INFO(diagnostic.line << ": " << diagnostic.message);
    }

    CHECK(result.succeeded());
}
