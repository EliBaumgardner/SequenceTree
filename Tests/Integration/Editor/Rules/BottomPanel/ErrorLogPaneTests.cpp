#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <string_view>
#include <vector>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;

TEST_CASE("the error log lists every compile error of a rule with its place and the rule's name", "[editor][rules][errorlog]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ErrorLogPane pane;

    const int ruleId     = 4;
    const int paneWidth  = 500;
    const int paneHeight = 200;

    const std::vector<ScriptDiagnostic> diagnostics { { "Unknown field 'pich' on Node", 14, 22, 4 }, { "Expected ';'", 20, 3, 1 } };

    pane.setLookAndFeel(&lookAndFeel);
    pane.setSize(paneWidth, paneHeight);
    pane.showDiagnostics(ruleId, "ArpWalk", diagnostics);

    REQUIRE(pane.rowList.rows.size() == 2);
    REQUIRE(pane.locations.size() == 2);

    CHECK(pane.rowList.rows[0].text == "Unknown field 'pich' on Node");
    CHECK(pane.rowList.rows[0].detail == "Ln 14:22");
    CHECK(pane.rowList.rows[0].badge == "ArpWalk");
    CHECK(pane.rowList.rows[1].text == "Expected ';'");
    CHECK(pane.rowList.rows[1].detail == "Ln 20:3");
    CHECK(pane.locations[1].ruleId == ruleId);
    CHECK(pane.locations[1].line == 20);
    CHECK(pane.locations[1].column == 3);
    CHECK(pane.rowList.getHeight() >= pane.viewport.getMaximumVisibleHeight());
}

TEST_CASE("a new compile replaces the error log's rows, and a clean compile leaves it empty", "[editor][rules][errorlog]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ErrorLogPane pane;

    const int ruleId     = 1;
    const int paneWidth  = 500;
    const int paneHeight = 200;

    const std::vector<ScriptDiagnostic> twoErrors { { "first", 1, 1, 1 }, { "second", 2, 1, 1 } };
    const std::vector<ScriptDiagnostic> oneError  { { "only", 3, 5, 1 } };
    const std::vector<ScriptDiagnostic> noErrors;

    pane.setLookAndFeel(&lookAndFeel);
    pane.setSize(paneWidth, paneHeight);

    pane.showDiagnostics(ruleId, "Default", twoErrors);
    pane.showDiagnostics(ruleId, "Default", oneError);

    REQUIRE(pane.rowList.rows.size() == 1);
    CHECK(pane.rowList.rows[0].text == "only");
    CHECK(pane.locations.size() == 1);

    pane.showDiagnostics(ruleId, "Default", noErrors);

    CHECK(pane.rowList.rows.empty());
    CHECK(pane.locations.empty());
    CHECK(pane.rowList.emptyText.isNotEmpty());
}

TEST_CASE("clicking an error log row asks to go to that error's place in its rule", "[editor][rules][errorlog]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ErrorLogPane pane;

    const int ruleId     = 7;
    const int paneWidth  = 500;
    const int paneHeight = 200;
    const int missingRow = 5;

    const std::vector<ScriptDiagnostic> diagnostics { { "first", 2, 4, 1 }, { "second", 9, 11, 1 } };

    ErrorLogPane::Location reached;

    int navigations = 0;

    pane.setLookAndFeel(&lookAndFeel);
    pane.setSize(paneWidth, paneHeight);
    pane.showDiagnostics(ruleId, "Default", diagnostics);

    pane.onNavigateToLocation = [&reached, &navigations](ErrorLogPane::Location location) {
        reached = location;

        ++navigations;
    };

    REQUIRE(pane.rowList.onRowClicked != nullptr);

    pane.rowList.onRowClicked(1);

    CHECK(navigations == 1);
    CHECK(reached.ruleId == ruleId);
    CHECK(reached.line == 9);
    CHECK(reached.column == 11);

    pane.rowList.onRowClicked(missingRow);
    pane.rowList.onRowClicked(-1);

    CHECK(navigations == 1);
}

TEST_CASE("a fault's message keeps characters outside ASCII", "[editor][rules][errorlog]")
{
    const std::string_view messageBytes = "rule:3: gr\xc3\xb6\xc3\x9f";

    const juce::String reason = juce::String::fromUTF8("gr\xc3\xb6\xc3\x9f");

    ScriptFault fault;

    fault.kind = ScriptFaultKind::RuntimeError;

    std::ranges::copy(messageBytes, fault.message.begin());

    CHECK(ErrorLogPane::faultReason(fault) == reason);
}
