#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Editors/LogConsoleView.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

TEST_CASE("a log console following its end keeps the newest entry in view", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int entryCount   = 100;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    for (int index = 0; index < entryCount; ++index) {
        view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", juce::String(index) });
    }

    CHECK(view.entries.size() == entryCount);
    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::FollowsEnd);
    CHECK(view.firstVisibleLine == entryCount - visibleLines);
    CHECK(view.entryIndexAt(0) == entryCount - visibleLines);
    CHECK(view.entryIndexAt(viewHeight - 1) == entryCount - 1);
}

TEST_CASE("scrolling a log console away from its end holds the view until it returns to the end", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int entryCount   = 100;
    const int heldLine     = 40;
    const int addedLater   = 5;
    const int pastTheEnd   = 1000;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;
    const int lastFirst    = entryCount + addedLater - visibleLines;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    for (int index = 0; index < entryCount; ++index) {
        view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", juce::String(index) });
    }

    view.scrollToLine(heldLine);

    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::Held);
    CHECK(view.firstVisibleLine == heldLine);

    for (int index = 0; index < addedLater; ++index) {
        view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", "later" });
    }

    CHECK(view.firstVisibleLine == heldLine);

    view.scrollToLine(pastTheEnd);

    CHECK(view.firstVisibleLine == lastFirst);
    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::FollowsEnd);

    view.scrollToLine(-pastTheEnd);

    CHECK(view.firstVisibleLine == 0);
    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::Held);
}

TEST_CASE("a full log console drops its oldest entry and a held view stays on the same lines", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int overflow     = 5;
    const int heldLine     = 50;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;
    const int fullCount    = ArsNovaUI::LogConsoleView::capacity;
    const int totalCount   = fullCount + overflow;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    for (int index = 0; index < totalCount; ++index) {
        view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", juce::String(index) });
    }

    CHECK(view.entries.size() == static_cast<size_t>(fullCount));
    CHECK(view.entries.front().text == juce::String(overflow));
    CHECK(view.entries.back().text == juce::String(totalCount - 1));

    view.scrollToLine(heldLine);
    view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", "newest" });

    CHECK(view.entries.size() == static_cast<size_t>(fullCount));
    CHECK(view.firstVisibleLine == heldLine - 1);
    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::Held);
}

TEST_CASE("a log console points below its last entry at no entry", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;
    const int secondLineY  = ArsNovaUI::LogConsoleView::lineHeight + 1;
    const int fifthLineY   = ArsNovaUI::LogConsoleView::lineHeight * 4 + 1;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "Build", "compiled" });
    view.append({ ArsNovaUI::LogConsoleView::Severity::Error, "Fault", "step budget exceeded", 7 });

    CHECK(view.firstVisibleLine == 0);
    CHECK(view.entryIndexAt(0) == 0);
    CHECK(view.entryIndexAt(secondLineY) == 1);
    CHECK(view.entryIndexAt(fifthLineY) == -1);
    CHECK(view.entryIndexAt(-1) == -1);
}

TEST_CASE("a log console joins its entries into one text with their categories", "[editor][rules][console]")
{
    ArsNovaUI::LogConsoleView view;

    view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "Build", "compiled 'Default'" });
    view.append({ ArsNovaUI::LogConsoleView::Severity::Muted, "", "pitch=60" });
    view.append({ ArsNovaUI::LogConsoleView::Severity::Error, "Fault", "step budget exceeded" });

    CHECK(view.joinedText() == "[Build] compiled 'Default'\npitch=60\n[Fault] step budget exceeded");
}

TEST_CASE("clearing a log console empties it and follows the end again", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int entryCount   = 30;
    const int heldLine     = 5;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    for (int index = 0; index < entryCount; ++index) {
        view.append({ ArsNovaUI::LogConsoleView::Severity::Info, "User", juce::String(index) });
    }

    view.scrollToLine(heldLine);
    view.clear();

    CHECK(view.entries.empty());
    CHECK(view.firstVisibleLine == 0);
    CHECK(view.scroll == ArsNovaUI::LogConsoleView::Scroll::FollowsEnd);
    CHECK(view.joinedText().isEmpty());
}

TEST_CASE("a log console paints its lines over the window colour", "[editor][rules][console]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    ArsNovaUI::LogConsoleView view;

    const int viewWidth    = 600;
    const int visibleLines = 10;
    const int viewHeight   = visibleLines * ArsNovaUI::LogConsoleView::lineHeight;
    const int emptyRow     = viewHeight - 2;
    const int emptyColumn  = viewWidth / 2;

    view.setLookAndFeel(&lookAndFeel);
    view.setSize(viewWidth, viewHeight);

    view.append({ ArsNovaUI::LogConsoleView::Severity::Warning, "Warn", "dropped notes" });
    view.append({ ArsNovaUI::LogConsoleView::Severity::Success, "Build", "live", 2 });

    const juce::Image image = view.createComponentSnapshot(view.getLocalBounds(), true, 1.0f);

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    CHECK(pixels.getPixelColour(emptyColumn, emptyRow) == lookAndFeel.windowColour);
}
