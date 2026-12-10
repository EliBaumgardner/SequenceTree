#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Menus/ContextMenu.h>

TEST_CASE("a context menu hosted inside its window is a child of the top-level component, so its text editors can take key presses", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component topLevel;

    juce::TextButton target;

    ArsNovaUI::ContextMenu menu;

    topLevel.setLookAndFeel(&lookAndFeel);
    topLevel.setSize(400, 300);
    topLevel.addAndMakeVisible(target);

    target.setBounds(10, 250, 40, 20);

    const int childrenBefore = topLevel.getNumChildComponents();

    menu.hosting = ArsNovaUI::ContextMenu::Hosting::InsideWindow;
    menu.addItem("repeat", ArsNovaUI::ContextMenu::ItemKind::Toggle, []() {});
    menu.show(target);

    CHECK(topLevel.getNumChildComponents() == childrenBefore + 1);

    juce::PopupMenu::dismissAllActiveMenus();

    topLevel.setLookAndFeel(nullptr);
}

TEST_CASE("a menu hosted inside the window is parented to the outermost zoomed component, so it is drawn at the zoom of the content", "[editor][menu]")
{
    juce::Component window;
    juce::Component content;
    juce::Component bar;
    juce::Component button;

    window.addAndMakeVisible(content);
    content.addAndMakeVisible(bar);
    bar.addAndMakeVisible(button);

    content.setTransform(juce::AffineTransform::scale(2.0f));

    CHECK(ArsNovaUI::ContextMenu::insideHost(button) == &content);
    CHECK(ArsNovaUI::ContextMenu::insideHost(content) == &window);
}

static juce::PopupMenu::CustomComponent* findCustomItem(juce::Component& parent, int& skip)
{
    for (juce::Component* const child : parent.getChildren()) {
        if (auto* const item = dynamic_cast<juce::PopupMenu::CustomComponent*>(child)) {
            if (skip == 0) {
                return item;
            }

            --skip;
            continue;
        }

        if (juce::PopupMenu::CustomComponent* const found = findCustomItem(*child, skip)) {
            return found;
        }
    }

    return nullptr;
}

TEST_CASE("clicking a live toggle runs its action and leaves the menu open, with the toggle filling its row like an ordinary item", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::Component topLevel;

    juce::TextButton target;

    ArsNovaUI::ContextMenu menu;

    int chosen = 0;

    topLevel.setLookAndFeel(&lookAndFeel);
    topLevel.setSize(400, 300);
    topLevel.addAndMakeVisible(target);

    target.setBounds(10, 250, 40, 20);

    menu.hosting = ArsNovaUI::ContextMenu::Hosting::InsideWindow;
    menu.addLiveToggle("pitch",    [&chosen]() { chosen = 1; }, [&chosen]() { return chosen == 1; });
    menu.addLiveToggle("duration", [&chosen]() { chosen = 2; }, [&chosen]() { return chosen == 2; });
    menu.show(target);

    int itemsBefore = 1;

    juce::PopupMenu::CustomComponent* const durationItem = findCustomItem(topLevel, itemsBefore);

    REQUIRE(durationItem != nullptr);
    REQUIRE(durationItem->getParentComponent() != nullptr);

    CHECK(durationItem->getBounds() == durationItem->getParentComponent()->getLocalBounds());

    const juce::Point<float> inside = durationItem->getLocalBounds().getCentre().toFloat();

    const juce::MouseEvent click(juce::Desktop::getInstance().getMainMouseSource(), inside, juce::ModifierKeys::leftButtonModifier,
                                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                 juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, durationItem, durationItem,
                                 juce::Time::getCurrentTime(), inside, juce::Time::getCurrentTime(), 1, false);

    durationItem->mouseUp(click);

    CHECK(chosen == 2);
    CHECK(juce::PopupMenu::dismissAllActiveMenus());

    topLevel.setLookAndFeel(nullptr);
}
