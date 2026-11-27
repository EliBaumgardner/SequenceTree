#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Editor/PluginEditor.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Ornaments/OrnamentWindow.h"

#include <ArsNovaUI/Editors/FilePage.h>
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Processor/Document/TraversalRuleState.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Graph/NodeFactory.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include "Editor/Bars/Titlebar.h"
#include "Editor/Bars/MenuFieldRow.h"
#include "Editor/Paint/PaintSettingsPane.h"

#include <array>
#include <memory>
#include <set>
#include <vector>

struct EditorFormat
{
    const char*                       name;
    juce::AudioProcessor::WrapperType wrapperType;
};

static const std::array<EditorFormat, 3> editorFormats { {
    { "Standalone", juce::AudioProcessor::wrapperType_Standalone },
    { "VST3",       juce::AudioProcessor::wrapperType_VST3 },
    { "AU",         juce::AudioProcessor::wrapperType_AudioUnit }
} };

static constexpr int   nodeRadius   = 25;
static constexpr int   firstColumn  = 100;
static constexpr int   secondColumn = 200;
static constexpr int   firstRow     = 100;
static constexpr int   secondRow    = 200;
static constexpr float visibleInset = 100.0f;

static std::unique_ptr<SequenceTreeAudioProcessor> makeProcessor(juce::AudioProcessor::WrapperType wrapperType)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(wrapperType);

    auto processor = std::make_unique<SequenceTreeAudioProcessor>();

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);

    return processor;
}

static juce::Point<int> visibleWorldOrigin(const NodeCanvas& canvas)
{
    const juce::AffineTransform screenToWorld = canvas.viewTransform.inverted();
    const juce::Point<float>    screenPoint { visibleInset, visibleInset };

    return screenPoint.transformedBy(screenToWorld).toInt();
}

static void addVariedGraph(GraphState& graph, const juce::Point<int>& origin)
{
    const int firstX  = origin.x + firstColumn;
    const int secondX = origin.x + secondColumn;
    const int firstY  = origin.y + firstRow;
    const int secondY = origin.y + secondRow;

    NodeFactory(graph, nullptr).createRootNode({ origin.x, origin.y, nodeRadius });

    const juce::ValueTree root   = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);
    const int             rootId = root.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree first   = NodeFactory(graph, nullptr).createNode(rootId, ValueTreeIdentifiers::NodeData, { firstX, origin.y, nodeRadius });
    const int             firstId = first.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree second   = NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::NodeData, { secondX, origin.y, nodeRadius });
    const int             secondId = second.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorRoot   = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, { origin.x, secondY, nodeRadius });
    const int             modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> members { firstId, secondId };

    NodeFactory(graph, nullptr).createTraversalFlagNode(rootId, { firstX, firstY, nodeRadius });
    NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, { firstX, secondY, nodeRadius });
    NodeFactory(graph, nullptr).createEncapsulator(members);
}

static juce::Image drawEditor(juce::AudioProcessorEditor& editor)
{
    return editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
}

static int countDistinctColours(const juce::Image& image)
{
    std::set<juce::uint32> colours;

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            colours.insert(pixels.getPixelColour(x, y).getARGB());
        }
    }

    return static_cast<int>(colours.size());
}

static bool imagesDiffer(const juce::Image& first, const juce::Image& second)
{
    if (first.getBounds() != second.getBounds()) {
        return true;
    }

    const juce::Image::BitmapData firstPixels(first, juce::Image::BitmapData::readOnly);
    const juce::Image::BitmapData secondPixels(second, juce::Image::BitmapData::readOnly);

    for (int y = 0; y < first.getHeight(); ++y) {
        for (int x = 0; x < first.getWidth(); ++x) {
            if (firstPixels.getPixelColour(x, y) != secondPixels.getPixelColour(x, y)) {
                return true;
            }
        }
    }

    return false;
}


TEST_CASE("the editor opens and draws under every plugin format, at its opening size and at its smallest", "[editor]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);

        REQUIRE(processor->wrapperType == format.wrapperType);

        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        const int minimumWidth  = editor->getConstrainer()->getMinimumWidth();
        const int minimumHeight = editor->getConstrainer()->getMinimumHeight();

        CHECK(minimumWidth > 0);
        CHECK(minimumHeight > 0);
        CHECK(editor->getWidth() >= minimumWidth);
        CHECK(editor->getHeight() >= minimumHeight);

        const juce::Image openingImage = drawEditor(*editor);

        CHECK(countDistinctColours(openingImage) > 1);

        editor->setSize(minimumWidth, minimumHeight);

        const juce::Image smallestImage = drawEditor(*editor);

        CHECK(smallestImage.getWidth() == minimumWidth);
        CHECK(smallestImage.getHeight() == minimumHeight);
        CHECK(countDistinctColours(smallestImage) > 1);
    }
}

TEST_CASE("nodes, flags, modulators and groups added to the graph show up in the drawn editor under every plugin format", "[editor]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);

        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

        const juce::Point<int> origin = visibleWorldOrigin(*sequenceTreeEditor.nodeCanvas);

        const juce::Image emptyImage = drawEditor(*editor);

        addVariedGraph(processor->document.graphState, origin);

        sequenceTreeEditor.nodeCanvas->handleAsyncUpdate();

        const juce::Image graphImage = drawEditor(*editor);

        CHECK(imagesDiffer(emptyImage, graphImage));
    }
}

TEST_CASE("a command the ornament window does not list falls through to the editor, and its undo and redo stay with the window", "[editor][commands]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    juce::ApplicationCommandTarget* const editorTarget = &sequenceTreeEditor;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    EditorCommandManager         commandManager(sequenceTreeEditor);

    OrnamentWindow window(lookAndFeel, processor->document.ornamentLibraries, processor->document.canvasSettings, processor->document.ornamentUndoManager, commandManager);

    const juce::Point<int> windowSize = window.narrowestSize();

    window.setSize(windowSize.x, windowSize.y);
    window.addToDesktop(0);
    window.setVisible(true);
    window.grabKeyboardFocus();

    REQUIRE(juce::Component::getCurrentlyFocusedComponent() == &window);

    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::undo) == &window);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::redo) == &window);

    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::del) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::copy) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::paste) == editorTarget);
    CHECK(commandManager.getFirstCommandTarget(juce::StandardApplicationCommandIDs::selectAll) == editorTarget);
}

TEST_CASE("the traversal rules window titlebar over the side panel is the panel colour from edge to edge", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    TraversalRuleState           ruleState;
    juce::UndoManager            undoManager;

    TraversalRulesWindow window(lookAndFeel, ruleState, undoManager);

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    const juce::Image image = window.createComponentSnapshot(window.getLocalBounds(), true, 1.0f);

    const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);

    const int outlineThickness = 1;
    const int headerRow        = outlineThickness;
    const int belowBarRow      = ArsNovaUI::Theme::barHeight + 1;

    int sideEdge = outlineThickness;

    while (sideEdge < pixels.width && pixels.getPixelColour(sideEdge, belowBarRow) == lookAndFeel.surfaceColour) {
        ++sideEdge;
    }

    REQUIRE(sideEdge > outlineThickness);

    for (int column = outlineThickness; column < sideEdge; ++column) {
        INFO("column " << column);

        CHECK(pixels.getPixelColour(column, headerRow) == lookAndFeel.surfaceColour);
    }
}

TEST_CASE("opening the editor leaves the patch without unsaved changes under every plugin format", "[editor][patch]")
{
    for (const EditorFormat& format : editorFormats) {
        INFO(format.name);

        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);

        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        CHECK_FALSE(processor->document.unsavedChanges.hasChanges.load());
    }
}

TEST_CASE("the plugin formats reserve room for the host sync button that the standalone does not show", "[editor]")
{
    std::vector<int> minimumWidths;

    for (const EditorFormat& format : editorFormats) {
        const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(format.wrapperType);

        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

        REQUIRE(editor != nullptr);

        minimumWidths.push_back(editor->getConstrainer()->getMinimumWidth());
    }

    CHECK(minimumWidths[1] > minimumWidths[0]);
    CHECK(minimumWidths[2] > minimumWidths[0]);
}

TEST_CASE("a context menu hosted inside its window is a child of the top-level component, so its text editors can take key presses", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    juce::Component              topLevel;
    juce::TextButton             target;

    topLevel.setLookAndFeel(&lookAndFeel);
    topLevel.setSize(400, 300);
    topLevel.addAndMakeVisible(target);

    target.setBounds(10, 250, 40, 20);

    ArsNovaUI::ContextMenu menu;

    menu.hosting = ArsNovaUI::ContextMenu::Hosting::InsideWindow;

    menu.addItem("repeat", ArsNovaUI::ContextMenu::ItemKind::Toggle, []() {});

    const int childrenBefore = topLevel.getNumChildComponents();

    menu.show(target);

    CHECK(topLevel.getNumChildComponents() == childrenBefore + 1);

    juce::PopupMenu::dismissAllActiveMenus();

    topLevel.setLookAndFeel(nullptr);
}

TEST_CASE("a labeled editor starts its label after the left inset, so a menu row lines up with the menu's own item text", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    juce::UndoManager            undoManager;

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
    juce::UndoManager            undoManager;

    MenuFieldRow row(undoManager);

    const int width  = ArsNovaUI::Theme::menuContentWidth;
    const int height = ArsNovaUI::Theme::popupMenuItemHeight;

    row.setBounds(0, 0, width, height);

    const int editorRight = width - MenuFieldRow::edgeInset;
    const int editorTop   = (height - MenuFieldRow::controlHeight) / 2;

    CHECK(row.label.getX() == MenuFieldRow::labelInset);
    CHECK(row.label.getRight() == editorRight - MenuFieldRow::controlWidth);
    CHECK(row.editor.getWidth() == MenuFieldRow::controlWidth);
    CHECK(row.editor.getHeight() == MenuFieldRow::controlHeight);
    CHECK(row.editor.getRight() == editorRight);
    CHECK(row.editor.getY() == editorTop);
    CHECK(row.editor.backdrop == ArsNovaUI::ValueEditor::Backdrop::None);
}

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

TEST_CASE("a popup's text rows and field rows start their text at one x, and a row's highlight and a separator stay inside the drawn box", "[editor][menu]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    juce::UndoManager            undoManager;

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
    row.label.setText("count", juce::dontSendNotification);
    row.setBounds(0, 0, rowWidth, itemHeight);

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

TEST_CASE("the paint settings pane sits above its anchor with its visible box level with the anchor's left edge", "[editor][paint]")
{
    const int shadow = ArsNovaUI::Theme::popupMenuShadowRadius;

    const juce::Rectangle<int> anchor(100, 400, 24, 24);
    const juce::Rectangle<int> limits(0, 0, 800, 600);
    const juce::Rectangle<int> edgeAnchor(0, 400, 24, 24);

    const juce::Rectangle<int> pane     = PaintSettingsPane::boundsAbove(anchor, limits);
    const juce::Rectangle<int> edgePane = PaintSettingsPane::boundsAbove(edgeAnchor, limits);

    const int boxLeft   = pane.getX() + shadow;
    const int boxBottom = pane.getBottom() - shadow;
    const int gapTop    = anchor.getY() - PaintSettingsPane::anchorGap;

    CHECK(boxLeft == anchor.getX());
    CHECK(boxBottom == gapTop);
    CHECK(pane.getWidth() == PaintSettingsPane::paneWidth);
    CHECK(pane.getHeight() == PaintSettingsPane::paneHeight);
    CHECK(limits.contains(edgePane));
}

static PaintSettingsPane* findPaintSettingsPane(juce::Component& root)
{
    if (PaintSettingsPane* const pane = dynamic_cast<PaintSettingsPane*>(&root)) {
        return pane;
    }

    for (juce::Component* const child : root.getChildren()) {
        if (PaintSettingsPane* const found = findPaintSettingsPane(*child)) {
            return found;
        }
    }

    return nullptr;
}

TEST_CASE("the brush settings stay open over the canvas only while the paint tool is active", "[editor][paint]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    PaintSettingsPane* const pane = findPaintSettingsPane(*editor);

    REQUIRE(pane != nullptr);

    CHECK_FALSE(pane->isVisible());

    sequenceTreeEditor.nodeCanvas->setActiveTool(NodeCanvas::CanvasTool::Paint);

    CHECK(pane->isVisible());
    CHECK(pane->settings.getParentComponent() == pane);
    CHECK_FALSE(pane->getBounds().isEmpty());

    sequenceTreeEditor.nodeCanvas->setActiveTool(NodeCanvas::CanvasTool::None);

    CHECK_FALSE(pane->isVisible());
}

static ArsNovaUI::IconButton* findDialogButton(const juce::String& label)
{
    juce::Component* const panel = juce::ModalComponentManager::getInstance()->getModalComponent(0);

    REQUIRE(panel != nullptr);

    for (juce::Component* child : panel->getChildren()) {
        auto* const button = dynamic_cast<ArsNovaUI::IconButton*>(child);

        if (button != nullptr && button->state.text == label) {
            return button;
        }
    }

    return nullptr;
}

TEST_CASE("leaving a patch with unsaved changes asks first, and the dialog offers cancel, which closes it without leaving", "[editor][patch]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    auto* const treeEditor = dynamic_cast<SequenceTreeAudioProcessorEditor*>(editor.get());

    REQUIRE(treeEditor != nullptr);

    int leaveCount = 0;

    processor->document.unsavedChanges.setHasChanges(true);

    treeEditor->titleBar->patchControls.leavePatch([&leaveCount]() { ++leaveCount; });

    CHECK(leaveCount == 0);

    ArsNovaUI::IconButton* const cancelButton = findDialogButton("Cancel");

    REQUIRE(cancelButton != nullptr);

    cancelButton->onClick();

    CHECK(leaveCount == 0);
    CHECK(juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0);
}

template <typename ComponentType>
static ComponentType* findComponentOfType(juce::Component& root)
{
    if (ComponentType* const found = dynamic_cast<ComponentType*>(&root)) {
        return found;
    }

    for (juce::Component* const child : root.getChildren()) {
        if (ComponentType* const found = findComponentOfType<ComponentType>(*child)) {
            return found;
        }
    }

    return nullptr;
}

static int addNoteNode(GraphState& graph, int parentNodeId, juce::Point<int> position, int pitch)
{
    const juce::ValueTree node   = NodeFactory(graph, nullptr).createNode(parentNodeId, ValueTreeIdentifiers::NodeData, { position.x, position.y, nodeRadius });
    const int             nodeId = node.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    juce::ValueTree note = graph.getMidiNotes(nodeId).getChild(0);

    REQUIRE(note.isValid());

    note.setProperty(ValueTreeIdentifiers::MidiPitch, pitch, nullptr);

    return nodeId;
}

static int addRootAt(GraphState& graph, juce::Point<int> position)
{
    NodeFactory(graph, nullptr).createRootNode({ position.x, position.y, nodeRadius });

    const juce::ValueTree root = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);

    return root.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

static int pitchOf(GraphState& graph, int nodeId)
{
    return graph.getMidiNotes(nodeId).getChild(0).getProperty(ValueTreeIdentifiers::MidiPitch);
}

TEST_CASE("a traversal colour picked in the traversal menu is one undo step", "[editor][menu][undo]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    GraphState& graph = processor->document.graphState;

    addRootAt(graph, visibleWorldOrigin(*sequenceTreeEditor.nodeCanvas));

    sequenceTreeEditor.nodeCanvas->handleAsyncUpdate();

    TraversalMenu* const traversalMenu = findComponentOfType<TraversalMenu>(*editor);

    REQUIRE(traversalMenu != nullptr);
    REQUIRE(graph.traversals.map.getNumChildren() > 0);

    const juce::ValueTree traversalData = graph.traversals.map.getChild(0);
    const int             traversalId   = traversalData.getProperty(ValueTreeIdentifiers::TraversalId);

    traversalMenu->selectTraversal(traversalId);

    const juce::String originalColour = traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString();
    const juce::String pickedColour   = juce::Colours::red.toString();

    REQUIRE(originalColour != pickedColour);

    processor->document.undoManager.beginNewTransaction();

    traversalMenu->colourSelector.onColourPicked(juce::Colours::red);

    CHECK(traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString() == pickedColour);

    processor->document.undoManager.undo();

    CHECK(traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString() == originalColour);
}

TEST_CASE("a brush stroke on the value field is one undo step", "[editor][paint][undo]")
{
    static constexpr int lowPitch = 30;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = *static_cast<SequenceTreeAudioProcessorEditor&>(*editor).nodeCanvas;
    GraphState& graph  = processor->document.graphState;

    const juce::Point<int> origin = visibleWorldOrigin(canvas);

    const int rootId = addRootAt(graph, origin);
    const int nodeId = addNoteNode(graph, rootId, origin + juce::Point<int> { firstColumn, firstRow }, lowPitch);

    canvas.handleAsyncUpdate();

    canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

    const ArsNovaUI::CanvasNode* const node = canvas.nodeManager.find(nodeId);

    REQUIRE(node != nullptr);

    const juce::Point<float> nodeOnScreen = node->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);

    canvas.valueField.paintStroke(nodeOnScreen, true);
    canvas.valueField.endStroke();

    REQUIRE(pitchOf(graph, nodeId) > lowPitch);

    processor->document.undoManager.undo();

    CHECK(pitchOf(graph, nodeId) == lowPitch);
}

TEST_CASE("panning the canvas during a brush stroke paints each node from its own value and not from what lay at its new place before", "[editor][paint]")
{
    static constexpr int   highPitch    = 120;
    static constexpr int   lowPitch     = 10;
    static constexpr int   midPitch     = 64;
    static constexpr float strokeOffset = 150.0f;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = *static_cast<SequenceTreeAudioProcessorEditor&>(*editor).nodeCanvas;
    GraphState& graph  = processor->document.graphState;

    const juce::Point<int> origin = visibleWorldOrigin(canvas);

    const int rootId = addRootAt(graph, origin);
    const int highId = addNoteNode(graph, rootId, origin + juce::Point<int> { firstColumn, firstRow }, highPitch);
    const int lowId  = addNoteNode(graph, rootId, origin + juce::Point<int> { secondColumn, firstRow }, lowPitch);

    canvas.handleAsyncUpdate();

    canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

    const ArsNovaUI::CanvasNode* const highNode = canvas.nodeManager.find(highId);
    const ArsNovaUI::CanvasNode* const lowNode  = canvas.nodeManager.find(lowId);

    REQUIRE(highNode != nullptr);
    REQUIRE(lowNode != nullptr);

    const juce::Point<float> highOnScreen = highNode->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);
    const juce::Point<float> lowOnScreen  = lowNode->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);
    const juce::Point<float> strokeStart  = highOnScreen + juce::Point<float> { 0.0f, strokeOffset };
    const juce::Point<float> panDistance  = highOnScreen - lowOnScreen;

    REQUIRE(strokeStart.y < static_cast<float>(canvas.getHeight()));

    canvas.valueField.paintStroke(strokeStart, true);

    const juce::AffineTransform pannedView = canvas.viewTransform.translated(panDistance);

    canvas.applyViewTransform(pannedView, canvas.valueField.viewZoom);

    canvas.valueField.paintStroke(highOnScreen, false);
    canvas.valueField.endStroke();

    CHECK(pitchOf(graph, lowId) < midPitch);
    CHECK(pitchOf(graph, highId) == highPitch);
}

TEST_CASE("a node menu stops listening for node selection when it is destroyed", "[editor][menu]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);

    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = *static_cast<SequenceTreeAudioProcessorEditor&>(*editor).nodeCanvas;

    const auto listenersBefore = canvas.nodeManager.nodeSelectedListeners.size();

    {
        NodeMenu nodeMenu(canvas, processor->document.graphState, processor->document.colourPresets, processor->document.undoManager);

        CHECK(canvas.nodeManager.nodeSelectedListeners.size() == listenersBefore + 1);
    }

    CHECK(canvas.nodeManager.nodeSelectedListeners.size() == listenersBefore);
}


TEST_CASE("the rules window shows a rule's source when it is changed from outside the window", "[editor][rules]")
{
    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    TraversalRuleState           ruleState;
    juce::UndoManager            undoManager;

    TraversalRulesWindow window(lookAndFeel, ruleState, undoManager);

    const juce::String changedSource = "class Walk { main() { advance(); } }";

    const int ruleId = ruleState.activeRuleId;

    ArsNovaUI::FilePage* shownPage = nullptr;

    window.setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    window.openRule(ruleId);

    ruleState.setRuleSource(ruleId, changedSource, nullptr);

    for (juce::Component* child : window.getChildren()) {
        if (auto* page = dynamic_cast<ArsNovaUI::FilePage*>(child)) {
            shownPage = page;
        }
    }

    REQUIRE(shownPage != nullptr);
    CHECK(shownPage->getDocument().getAllContent() == changedSource);
}
