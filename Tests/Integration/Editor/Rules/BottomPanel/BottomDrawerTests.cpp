#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Bars/BottomDrawer.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

TEST_CASE("a bottom drawer starts collapsed to its bar with every pane hidden", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;
    juce::Component errorPane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane }, { "Errors", &errorPane } });

    const int drawerWidth  = 800;
    const int parentHeight = 600;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Collapsed);
    CHECK(drawer.heightFor(parentHeight) == ArsNovaUI::BottomDrawer::barHeight);
    CHECK(consolePane.getParentComponent() == &drawer);
    CHECK(errorPane.getParentComponent() == &drawer);
    CHECK(drawer.resizer.getParentComponent() == &drawer);
    CHECK_FALSE(consolePane.isVisible());
    CHECK_FALSE(errorPane.isVisible());
    CHECK_FALSE(drawer.resizer.isVisible());
}

TEST_CASE("showing a tab opens the drawer on that tab's pane alone and tells the owner", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;
    juce::Component errorPane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane }, { "Errors", &errorPane } });

    const int drawerWidth  = 800;
    const int parentHeight = 600;
    const int errorTab     = 1;

    int layoutChanges = 0;
    int shownTab      = -1;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    drawer.onLayoutChanged = [&layoutChanges] { ++layoutChanges; };
    drawer.onTabShown      = [&shownTab](int tabIndex) { shownTab = tabIndex; };

    drawer.showTab(errorTab);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Expanded);
    CHECK(drawer.activeTab == errorTab);
    CHECK(errorPane.isVisible());
    CHECK_FALSE(consolePane.isVisible());
    CHECK(drawer.resizer.isVisible());
    CHECK(drawer.heightFor(parentHeight) == ArsNovaUI::BottomDrawer::barHeight + ArsNovaUI::BottomDrawer::defaultPaneHeight);
    CHECK(layoutChanges == 1);
    CHECK(shownTab == errorTab);
}

TEST_CASE("showing a tab lays the drawer out before telling the owner which tab is shown", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;
    juce::Component errorPane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane }, { "Errors", &errorPane } });

    const int drawerWidth = 800;
    const int errorTab    = 1;

    int layoutChanges          = 0;
    int layoutChangesWhenShown = -1;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    drawer.onLayoutChanged = [&layoutChanges] { ++layoutChanges; };
    drawer.onTabShown      = [&layoutChanges, &layoutChangesWhenShown](int) { layoutChangesWhenShown = layoutChanges; };

    drawer.showTab(errorTab);

    CHECK(layoutChangesWhenShown == 1);

    drawer.setLookAndFeel(nullptr);
}

TEST_CASE("clicking the open tab closes the drawer and clicking another tab switches to it", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;
    juce::Component errorPane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane }, { "Errors", &errorPane } });

    const int drawerWidth = 800;
    const int consoleTab  = 0;
    const int errorTab    = 1;

    int layoutChanges = 0;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    drawer.onLayoutChanged = [&layoutChanges] { ++layoutChanges; };

    drawer.tabClicked(consoleTab);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Expanded);
    CHECK(drawer.activeTab == consoleTab);
    CHECK(consolePane.isVisible());

    drawer.tabClicked(errorTab);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Expanded);
    CHECK(drawer.activeTab == errorTab);
    CHECK(errorPane.isVisible());
    CHECK_FALSE(consolePane.isVisible());

    drawer.tabClicked(errorTab);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Collapsed);
    CHECK_FALSE(errorPane.isVisible());
    CHECK_FALSE(consolePane.isVisible());
    CHECK_FALSE(drawer.resizer.isVisible());
    CHECK(layoutChanges == 3);

    drawer.collapse();

    CHECK(layoutChanges == 3);
}

TEST_CASE("a tab index outside the drawer's tabs changes nothing", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane } });

    const int drawerWidth  = 800;
    const int missingTab   = 3;
    const int negativeTab  = -1;

    int layoutChanges = 0;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    drawer.onLayoutChanged = [&layoutChanges] { ++layoutChanges; };

    drawer.showTab(missingTab);
    drawer.tabClicked(negativeTab);

    CHECK(drawer.state == ArsNovaUI::BottomDrawer::State::Collapsed);
    CHECK(drawer.activeTab == -1);
    CHECK(layoutChanges == 0);
}

TEST_CASE("the open drawer's height keeps its pane between the minimum and a share of the window", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane } });

    const int drawerWidth     = 800;
    const int parentHeight    = 600;
    const int tinyPaneHeight  = 10;
    const int hugePaneHeight  = 5000;
    const int largestDrawer   = juce::roundToInt(parentHeight * ArsNovaUI::BottomDrawer::maxPaneRatio);
    const int smallestDrawer  = ArsNovaUI::BottomDrawer::barHeight + ArsNovaUI::BottomDrawer::minPaneHeight;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);
    drawer.showTab(0);

    drawer.paneHeight = tinyPaneHeight;

    CHECK(drawer.heightFor(parentHeight) == smallestDrawer);

    drawer.paneHeight = hugePaneHeight;

    CHECK(drawer.heightFor(parentHeight) == largestDrawer);
}

TEST_CASE("the open drawer gives its pane the space between the top grip and the bar", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane } });

    const int drawerWidth  = 800;
    const int drawerHeight = 200;
    const int paneTop      = ArsNovaUI::BottomDrawer::resizerThickness;
    const int paneHeight   = drawerHeight - ArsNovaUI::BottomDrawer::resizerThickness - ArsNovaUI::BottomDrawer::barHeight;

    const juce::Rectangle<int> expectedPane    { 0, paneTop, drawerWidth, paneHeight };
    const juce::Rectangle<int> expectedResizer { 0, 0, drawerWidth, ArsNovaUI::BottomDrawer::resizerThickness };

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.showTab(0);
    drawer.setSize(drawerWidth, drawerHeight);

    CHECK(consolePane.getBounds() == expectedPane);
    CHECK(drawer.resizer.getBounds() == expectedResizer);
}

TEST_CASE("dragging the drawer's top grip sets its pane height, never below the minimum", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane } });

    const int drawerWidth     = 800;
    const int draggedHeight   = 300;
    const int collapsedHeight = 30;

    int layoutChanges = 0;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);
    drawer.showTab(0);

    drawer.onLayoutChanged = [&layoutChanges] { ++layoutChanges; };

    REQUIRE(drawer.resizer.onHeightDragged != nullptr);

    drawer.resizer.onHeightDragged(draggedHeight);

    CHECK(drawer.paneHeight == draggedHeight - ArsNovaUI::BottomDrawer::barHeight);
    CHECK(layoutChanges == 1);

    drawer.resizer.onHeightDragged(collapsedHeight);

    CHECK(drawer.paneHeight == ArsNovaUI::BottomDrawer::minPaneHeight);
    CHECK(layoutChanges == 2);
}

TEST_CASE("the drawer's bar is painted in the surface colour beside its tabs", "[editor][rules][drawer]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component consolePane;
    juce::Component errorPane;

    ArsNovaUI::BottomDrawer drawer({ { "Console", &consolePane }, { "Errors", &errorPane } });

    const int drawerWidth = 800;
    const int barMiddle   = ArsNovaUI::BottomDrawer::barHeight / 2;
    const int emptyColumn = drawerWidth / 2;

    drawer.setLookAndFeel(&lookAndFeel);
    drawer.setSize(drawerWidth, ArsNovaUI::BottomDrawer::barHeight);

    drawer.tabs[1].badgeCount  = 3;
    drawer.tabs[0].hasActivity = true;

    const juce::Image image = drawer.createComponentSnapshot(drawer.getLocalBounds(), true, 1.0f);

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    CHECK(pixels.getPixelColour(emptyColumn, barMiddle) == lookAndFeel.surfaceColour);
}
