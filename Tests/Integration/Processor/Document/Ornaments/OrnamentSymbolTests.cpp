#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/PublishedLibraries.h"
#include "Processor/Document/Ornaments/OrnamentSymbol.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include "Support/TemporaryFolder.h"
#include "Support/OrnamentFigures.h"

#include <vector>

TEST_CASE("a symbol's strokes survive publishing and reloading its library", "[ornament]")
{
    TemporaryFolder temporary;

    PublishedLibraries reloaded;

    juce::Path firstStroke;
    juce::Path secondStroke;

    juce::String uid;
    juce::String savedSymbol;

    firstStroke.startNewSubPath(0.1f, 0.5f);
    firstStroke.lineTo(0.9f, 0.5f);

    secondStroke.startNewSubPath(0.5f, 0.1f);
    secondStroke.lineTo(0.5f, 0.9f);

    {
        OrnamentLibraries libraries;

        PublishedLibraries published;

        published.load(temporary.folder);

        juce::ValueTree ornament = buildLowerGrace(libraries, {});

        OrnamentSymbol::addStroke(ornament, firstStroke, 0.05f, nullptr);
        OrnamentSymbol::addStroke(ornament, secondStroke, 0.1f, nullptr);

        REQUIRE(published.publish(ornament));

        uid         = ornament.getProperty(ValueTreeIdentifiers::OrnamentUid).toString();
        savedSymbol = ornament.getProperty(ValueTreeIdentifiers::OrnamentSymbol).toString();
    }

    reloaded.load(temporary.folder);

    REQUIRE(reloaded.libraries.getNumChildren() == 1);

    const juce::String storedSymbol = reloaded.libraries.getChild(0).getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, uid).getProperty(ValueTreeIdentifiers::OrnamentSymbol).toString();

    const std::vector<ArsNovaUI::SymbolStroke> strokes = OrnamentSymbol::read(storedSymbol);

    REQUIRE(strokes.size() == 2);

    CHECK(storedSymbol == savedSymbol);
    CHECK(strokes[0].width == Catch::Approx(0.05f));
    CHECK(strokes[1].width == Catch::Approx(0.1f));
    CHECK((strokes[0].path.getBounds() * 10.0f).toNearestInt() == juce::Rectangle<int>(1, 5, 8, 0));
    CHECK((strokes[1].path.getBounds() * 10.0f).toNearestInt() == juce::Rectangle<int>(5, 1, 0, 8));
}

TEST_CASE("a symbol saved before line widths reads at the default width", "[ornament]")
{
    const std::vector<ArsNovaUI::SymbolStroke> strokes = OrnamentSymbol::read("m 0.1 0.5 l 0.9 0.5");

    REQUIRE(strokes.size() == 1);

    CHECK(strokes[0].width == Catch::Approx(OrnamentSymbol::defaultStrokeWidth));
    CHECK((strokes[0].path.getBounds() * 10.0f).toNearestInt() == juce::Rectangle<int>(1, 5, 8, 0));
}

TEST_CASE("the eraser removes every part of a line's width under its circle, and only that", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::Path line;

    line.startNewSubPath(0.1f, 0.5f);
    line.lineTo(0.9f, 0.5f);

    juce::ValueTree ornament = libraries.addOrnament({}, nullptr);

    OrnamentSymbol::addStroke(ornament, line, 0.1f, nullptr);

    OrnamentSymbol::erase(ornament, { 0.5f, 0.58f }, 0.05f, nullptr);

    const std::vector<ArsNovaUI::SymbolStroke> strokes = OrnamentSymbol::read(ornament.getProperty(ValueTreeIdentifiers::OrnamentSymbol).toString());

    const juce::Rectangle<float> kept = strokes.at(0).path.getBounds();

    REQUIRE(strokes.size() == 1);

    CHECK(kept.getX() == Catch::Approx(0.1f).margin(0.001f));
    CHECK(kept.getRight() == Catch::Approx(0.9f).margin(0.001f));
    CHECK(strokes[0].path.getLength() == Catch::Approx(0.72f).margin(0.002f));
}
