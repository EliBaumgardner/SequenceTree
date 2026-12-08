#include <catch2/catch_test_macros.hpp>

#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include "Editor/Bars/MenuFieldRow.h"

static int leftmostInkColumn(const juce::Image& image, int columnLimit)
{
    for (int x = 0; x < columnLimit; ++x) {
        for (int y = 0; y < image.getHeight(); ++y) {
            if (image.getPixelAt(x, y).getAlpha() > 0) {
                return x;
            }
        }
    }

    return -1;
}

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

TEST_CASE("a labeled editor starts its label after the left inset, so a menu row lines up with the menu's own item text", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::UndoManager undoManager;

    ArsNovaUI::LabeledEditor field(undoManager);

    const int leftInset  = 20;
    const int labelWidth = 40;
    const int gap        = 6;
    const int width      = 150;
    const int height     = 18;

    field.leftInset  = leftInset;
    field.labelWidth = labelWidth;
    field.gap        = gap;
    field.setBounds(0, 0, width, height);

    CHECK(field.label.getX() == leftInset);
    CHECK(field.label.getWidth() == labelWidth);
    CHECK(field.editor.getX() == leftInset + labelWidth + gap);
}

TEST_CASE("a menu field row puts its label at the menu text inset and a standard-size control against the right edge, centred in the row", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::UndoManager undoManager;

    MenuFieldRow row(undoManager);

    const int width       = ArsNovaUI::Theme::menuContentWidth;
    const int height      = ArsNovaUI::Theme::popupMenuItemHeight;
    const int editorRight = width - MenuFieldRow::edgeInset;
    const int editorTop   = (height - MenuFieldRow::controlHeight) / 2;

    row.setBounds(0, 0, width, height);

    CHECK(row.label.getX() == MenuFieldRow::labelInset);
    CHECK(row.label.getRight() == editorRight - MenuFieldRow::controlWidth);
    CHECK(row.editor.getWidth() == MenuFieldRow::controlWidth);
    CHECK(row.editor.getHeight() == MenuFieldRow::controlHeight);
    CHECK(row.editor.getRight() == editorRight);
    CHECK(row.editor.getY() == editorTop);
    CHECK(row.editor.backdrop == ArsNovaUI::ValueEditor::Backdrop::None);
}

TEST_CASE("a popup's text rows and field rows start their text at one x, and a row's highlight and a separator stay inside the drawn box", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    juce::UndoManager undoManager;

    MenuFieldRow row(undoManager);

    const int border      = lookAndFeel.getPopupMenuBorderSize();
    const int shadow      = ArsNovaUI::Theme::popupMenuShadowRadius;
    const int itemHeight  = ArsNovaUI::Theme::popupMenuItemHeight;
    const int windowWidth = ArsNovaUI::Theme::menuContentWidth + border * 2;
    const int rowWidth    = windowWidth - border * 2;
    const int itemInset   = static_cast<int>(ArsNovaUI::Theme::popupMenuItemInset);
    const int lineInset   = ArsNovaUI::Theme::menuEdgeInset;

    const juce::Rectangle<int> itemArea(0, 0, windowWidth, itemHeight);

    juce::Image textImage(juce::Image::ARGB, windowWidth, itemHeight, true);
    juce::Image fieldImage(juce::Image::ARGB, windowWidth, itemHeight, true);
    juce::Image highlightImage(juce::Image::ARGB, windowWidth, itemHeight, true);
    juce::Image separatorImage(juce::Image::ARGB, windowWidth, itemHeight, true);

    row.setLookAndFeel(&lookAndFeel);
    row.setBounds(0, 0, rowWidth, itemHeight);

    row.label.setText("count", juce::dontSendNotification);

    {
        juce::Graphics textGraphics(textImage);
        juce::Graphics fieldGraphics(fieldImage);
        juce::Graphics highlightGraphics(highlightImage);
        juce::Graphics separatorGraphics(separatorImage);

        lookAndFeel.drawPopupMenuItem(textGraphics, itemArea, false, true, false, false, false, "count", {}, nullptr, nullptr);
        lookAndFeel.drawPopupMenuItem(highlightGraphics, itemArea, false, true, true, false, false, {}, {}, nullptr, nullptr);
        lookAndFeel.drawPopupMenuItem(separatorGraphics, itemArea, true, false, false, false, false, {}, {}, nullptr, nullptr);

        fieldGraphics.setOrigin(border, 0);

        row.paintEntireComponent(fieldGraphics, true);
    }

    const int labelRight = border + row.label.getRight();

    CHECK(leftmostInkColumn(textImage, labelRight) == leftmostInkColumn(fieldImage, labelRight));
    CHECK(leftmostInkColumn(highlightImage, windowWidth) == shadow + itemInset);
    CHECK(leftmostInkColumn(separatorImage, windowWidth) == shadow + lineInset);

    row.setLookAndFeel(nullptr);
}

TEST_CASE("a popup menu text item is the standard row height and at least the standard menu width, whatever its text", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    int shortWidth  = 0;
    int shortHeight = 0;
    int longWidth   = 0;
    int longHeight  = 0;

    lookAndFeel.getIdealPopupMenuItemSize("new", false, 0, shortWidth, shortHeight);
    lookAndFeel.getIdealPopupMenuItemSize("a patch with a very long descriptive name that cannot fit in the standard width", false, 0, longWidth, longHeight);

    CHECK(shortWidth == ArsNovaUI::Theme::menuContentWidth);
    CHECK(shortHeight == ArsNovaUI::Theme::popupMenuItemHeight);
    CHECK(longWidth > ArsNovaUI::Theme::menuContentWidth);
    CHECK(longHeight == ArsNovaUI::Theme::popupMenuItemHeight);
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

TEST_CASE("every context menu is hosted inside the window by default, so its fields can take typing", "[editor][menu]")
{
    const ArsNovaUI::ContextMenu menu;

    CHECK(menu.hosting == ArsNovaUI::ContextMenu::Hosting::InsideWindow);
}

TEST_CASE("a popup menu draws a rounded box with its own shadow around it, and no square frame over it", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    const int border     = lookAndFeel.getPopupMenuBorderSize();
    const int shadow     = ArsNovaUI::Theme::popupMenuShadowRadius;
    const int menuWidth  = ArsNovaUI::Theme::menuContentWidth + border * 2;
    const int menuHeight = ArsNovaUI::Theme::popupMenuItemHeight * 2 + border * 2;
    const int shadowMid  = shadow / 2;
    const int middleY    = menuHeight / 2;

    const juce::BorderSize<int> frame(border);

    juce::Image menuImage(juce::Image::ARGB, menuWidth, menuHeight, true);

    {
        juce::Graphics graphics(menuImage);

        lookAndFeel.drawPopupMenuBackgroundWithOptions(graphics, menuWidth, menuHeight, juce::PopupMenu::Options());
        lookAndFeel.drawResizableFrame(graphics, menuWidth, menuHeight, frame);
    }

    const juce::Colour corner     = menuImage.getPixelAt(0, 0);
    const juce::Colour boxCorner  = menuImage.getPixelAt(shadow, shadow);
    const juce::Colour shadowEdge = menuImage.getPixelAt(shadowMid, middleY);
    const juce::Colour centre     = menuImage.getPixelAt(menuWidth / 2, middleY);

    CHECK(border == ArsNovaUI::Theme::popupMenuPadding + shadow);
    CHECK(corner.getAlpha() == 0);
    CHECK(boxCorner != lookAndFeel.popupMenuColour);
    CHECK(shadowEdge.getAlpha() > 0);
    CHECK(centre == lookAndFeel.popupMenuColour);
}
