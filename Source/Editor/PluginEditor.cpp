#include "Processor/PluginProcessor.h"
#include "PluginEditor.h"
#include "OwnedWindows.h"
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Editor/Ornaments/OrnamentWindow.h"
#include <ArsNovaUI/Menus/SettingsMenu.h>


#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Processor/Document/ValueTreeIdentifiers.h"

SequenceTreeAudioProcessorEditor::SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor& p)
    : AudioProcessorEditor  (p),
      graphDocument         (p.document.graphState, p.document.undoManager, p.document.canvasSettings),
      notePreviewGestures   (p.playback.traversalSession, p.document.graphState.traversals),
      nodeCanvas            (graphDocument, p.bridge, p.document.ornamentLibraries, lookAndFeel),
      nodeController        (nodeCanvas, graphDocument, notePreviewGestures, p.document.ornamentLibraries),
      port                  (nodeCanvas),

      traversalMenu         (notePreviewGestures, p.document.graphState, p.document.colourPresets, p.document.undoManager),
      nodeMenu              (nodeCanvas, p.document.graphState, p.document.colourPresets, p.document.undoManager),
      menuArea              (nodeCanvas, traversalMenu, nodeMenu),
      titleBar              (p, nodeCanvas, nodeController, graphDocument, notePreviewGestures),
      bottomBar             (nodeCanvas, graphDocument, p.document.colourPresets, p.document.ornamentLibraries),

      canvasFrame           (nodeCanvas, menuArea, titleBar, bottomBar),
      audioProcessor        (p),
      nodeLimitWarning      (p.document.graphState, workspace),
      droppedNotesWarning   (p.bridge, p.playback.isPlaying, workspace),
      commandManager        (p, titleBar, nodeCanvas, port, nodeController.selectionGestures),

      traversalRulesLauncher("Traversal Rules", [this]() { return makeRulesWindow(); }),
      settingsLauncher      ("Settings", [this]() { return makeSettingsMenu(); }),
      ornamentLauncher      ("Ornaments", [this]() { return makeOrnamentWindow(); })
{
    loadInterfaceSettings();

    setLookAndFeel(&lookAndFeel);

    scaledView = std::make_unique<ArsNovaUI::ScaledView>(workspace, *interfaceSettings);

    wireCallbacks();

    audioProcessor.applyRestoredState();

    nodeCanvas.rebuildFromNodeMap(audioProcessor.document.graphState.nodeMap);

    titleBar.applyPlaybackState(audioProcessor.playback.isPlaying.load());

    nodeCanvas.addMouseListener(&nodeController, true);


    audioProcessor.document.graphState.nodeMap.addListener(&nodeCanvas.treeListener);

    workspace.addAndMakeVisible(port);
    workspace.addAndMakeVisible(canvasFrame);
    workspace.addAndMakeVisible(menuArea);
    workspace.addAndMakeVisible(titleBar);
    workspace.addAndMakeVisible(bottomBar);
    addAndMakeVisible(*scaledView);

    configureWindowSize();

    audioCommandFrames = juce::VBlankAttachment(this, [this](double) {
        lookAndFeel.frostedBackdropStale = true;

        if (audioProcessor.playback.playbackStateChanged.exchange(false)) {
            titleBar.applyPlaybackState(audioProcessor.playback.isPlaying.load());
        }

        if (audioProcessor.bridge.hasPendingCommands() || !nodeCanvas.asyncUpdates.empty()) {
            nodeCanvas.handleAsyncUpdate();
        }
    });
}

SequenceTreeAudioProcessorEditor::~SequenceTreeAudioProcessorEditor()
{
    OwnedWindows::release(traversalRulesLauncher);
    OwnedWindows::release(settingsLauncher);
    OwnedWindows::release(ornamentLauncher);

    if (keyListenerTarget != nullptr) {
        keyListenerTarget->removeKeyListener(commandManager.getKeyMappings());
    }

    nodeCanvas.removeMouseListener(&nodeController);

    audioProcessor.document.graphState.nodeMap.removeListener(&nodeCanvas.treeListener);

    setLookAndFeel(nullptr);
}

void SequenceTreeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll(lookAndFeel.windowColour);
}

void SequenceTreeAudioProcessorEditor::resized()
{
    scaledView->setBounds(getLocalBounds());

    const auto windowArea = workspace.getLocalBounds().reduced(ArsNovaUI::Theme::windowGutter);

    auto bounds = windowArea;

    const int barHeight       = ArsNovaUI::Theme::barHeight;
    const int panelSpacing    = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int menuBarWidth    = juce::roundToInt(barHeight * MenuArea::menuBarWidthRatio);
    const int resizerWidth    = juce::roundToInt(barHeight * MenuArea::resizerWidthRatio);
    const int fullMenuWidth   = menuBarWidth + resizerWidth + ArsNovaUI::Theme::menuContentWidth + panelSpacing * 2;
    const int barRowHeight    = MenuArea::stripHeight + barCanvasGap;

    menuWidth = juce::jlimit(minimumMenuWidth, fullMenuWidth, menuWidth);

    const int menuColumnWidth = menuWidth + ArsNovaUI::Theme::windowGutter;

    auto menuAreaBounds   = bounds.removeFromLeft(menuColumnWidth).withTrimmedRight(ArsNovaUI::Theme::windowGutter);
    auto titleArea        = bounds.removeFromTop(barRowHeight).withTrimmedBottom(barCanvasGap);
    auto bottomArea       = bounds.removeFromBottom(barRowHeight).withTrimmedTop(barCanvasGap);

    canvasFrame.canvasArea = bounds;

    menuArea   .setBounds(menuAreaBounds);
    titleBar   .setBounds(titleArea);
    bottomBar  .setBounds(bottomArea);
    port       .setBounds(windowArea);
    canvasFrame.setBounds(workspace.getLocalBounds());

    lookAndFeel.unfrostedArea = nodeCanvas.getLocalArea(&workspace, bounds);
}

void SequenceTreeAudioProcessorEditor::parentHierarchyChanged()
{
    auto* top = getTopLevelComponent();

    if (top == keyListenerTarget) {
        return;
    }

    if (keyListenerTarget != nullptr) {
        keyListenerTarget->removeKeyListener(commandManager.getKeyMappings());
    }

    keyListenerTarget = top;

    if (keyListenerTarget != nullptr) {
        keyListenerTarget->addKeyListener(commandManager.getKeyMappings());
    }
}

void SequenceTreeAudioProcessorEditor::configureWindowSize()
{
    scaledView->onZoomChanged = [this]() {
        const float                          zoom        = scaledView->zoom;
        const float                          zoomRatio   = scaledView->previousZoom / zoom;
        juce::Component* const               window      = getTopLevelComponent();
        const juce::Displays::Display* const display     = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());

        const float rescaledZoom = port.view.zoom * zoomRatio;

        const juce::Point<float> zoomOrigin = -port.getPosition().toFloat();

        menuWidth = juce::roundToInt(menuWidth * zoomRatio);

        port.setZoom(rescaledZoom, zoomOrigin);

        updateResizeLimits();

        resized();

        if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && display != nullptr) {
            window->setBounds(window->getBounds().constrainedWithin(display->userArea));
        }
    };

    setResizable(true, false);
    setSize(seedWidth, seedHeight);

    const int barsWidth            = juce::jmax(titleBar.narrowestWidth(), bottomBar.narrowestWidth());
    const int minimumContentWidth  = ArsNovaUI::Theme::windowGutter * horizontalGutterCount + minimumMenuWidth + barsWidth;
    const int minimumContentHeight = ArsNovaUI::Theme::windowGutter * verticalGutterCount + menuArea.narrowestHeight();

    scaledView->minimumContentSize = { minimumContentWidth, minimumContentHeight };

    scaledView->onZoomChanged();

    const int openingWidth  = juce::roundToInt(getConstrainer()->getMinimumWidth() * openingScale);
    const int openingHeight = juce::roundToInt(getConstrainer()->getMinimumHeight() * openingScale);

    setSize(openingWidth, openingHeight);
}

void SequenceTreeAudioProcessorEditor::updateResizeLimits()
{
    const int barsWidth        = juce::jmax(titleBar.narrowestWidth(), bottomBar.narrowestWidth());
    const int menuColumnWidth  = juce::jmax(menuWidth, minimumMenuWidth);

    scaledView->minimumContentSize.x = ArsNovaUI::Theme::windowGutter * horizontalGutterCount + menuColumnWidth + barsWidth;

    const juce::Point<int> minimumWindowSize = scaledView->scaledMinimumSize();

    setResizeLimits(minimumWindowSize.x, minimumWindowSize.y, maximumWindowSide, maximumWindowSide);

    if (getWidth() < getConstrainer()->getMinimumWidth()) {
        setSize(getConstrainer()->getMinimumWidth(), getHeight());
    }
}

void SequenceTreeAudioProcessorEditor::wireCallbacks()
{
    settingsLauncher.openingScale   = ArsNovaUI::SettingsMenu::openingScale;
    ornamentLauncher.openingScale   = OrnamentWindow::openingScale;
    titleBar.onDisplayModeChanged   = [this](Node::DisplayMode mode) { bottomBar.applyDisplayMode(mode); };
    menuArea.onSettingsClicked      = [this]() { OwnedWindows::show(settingsLauncher, menuArea); };
    menuArea.onRulesOpened          = [this]() { OwnedWindows::show(traversalRulesLauncher, menuArea); };
    traversalRulesLauncher.onClosed = [this]() { menuArea.setRulesSelected(false); };

    menuArea.onRulesClosed = [this]() {
        if (traversalRulesLauncher.window != nullptr) {
            OwnedWindows::release(traversalRulesLauncher);

            traversalRulesLauncher.window->setVisible(false);
        }
    };

    bottomBar.ornamentPane.onWindowRequested = [this]() { OwnedWindows::show(ornamentLauncher, bottomBar); };

    nodeCanvas.onActiveToolChanged = [this](NodeCanvas::CanvasTool tool) {
        titleBar.quaverTool->setSelected(tool == NodeCanvas::CanvasTool::NotePreview);

        bottomBar.applyActiveTool(tool);
    };

    port.onTransformChanged = [this](const juce::AffineTransform& viewTransform, float zoom) { nodeCanvas.applyViewTransform(viewTransform, zoom); };

    menuArea.resizer.onWidthDragged = [this](int newWidth) {
        menuWidth = newWidth;

        resized();

        updateResizeLimits();

        repaint();
    };
}

void SequenceTreeAudioProcessorEditor::loadInterfaceSettings()
{
    juce::PropertiesFile::Options interfaceSettingsOptions;

    interfaceSettingsOptions.applicationName     = "Interface";
    interfaceSettingsOptions.filenameSuffix      = ".settings";
    interfaceSettingsOptions.folderName          = JucePlugin_Name;
    interfaceSettingsOptions.osxLibrarySubFolder = "Application Support";
    interfaceSettings = std::make_unique<juce::PropertiesFile>(interfaceSettingsOptions);

    if (interfaceSettings->containsKey(ArsNovaUI::InterfaceIdentifiers::ThemeColour.toString())) {
        const juce::String savedThemeColour = interfaceSettings->getValue(ArsNovaUI::InterfaceIdentifiers::ThemeColour.toString());

        lookAndFeel.applyThemeColour(juce::Colour::fromString(savedThemeColour));
    }
}

std::unique_ptr<juce::Component> SequenceTreeAudioProcessorEditor::makeRulesWindow()
{
    std::unique_ptr<TraversalRulesWindow> content = std::make_unique<TraversalRulesWindow>(lookAndFeel, audioProcessor.document, audioProcessor.snapshots, audioProcessor.bridge, audioProcessor.playback.isPlaying, audioProcessor.projectTerminal);

    content->setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    return content;
}

std::unique_ptr<juce::Component> SequenceTreeAudioProcessorEditor::makeSettingsMenu()
{
    std::unique_ptr<ArsNovaUI::SettingsMenu> menu               = std::make_unique<ArsNovaUI::SettingsMenu>(lookAndFeel, *scaledView, audioProcessor.document.colourPresets, graphDocument.undoManager);
    std::unique_ptr<ArsNovaUI::NumberFormat> graphGridFormat    = std::make_unique<ArsNovaUI::NumberFormat>(GridMultiplier::minimumMultiplier, GridMultiplier::maximumMultiplier, ArsNovaUI::ValueFormat::editableDecimalPlaces);
    std::unique_ptr<ArsNovaUI::NumberFormat> ornamentGridFormat = std::make_unique<ArsNovaUI::NumberFormat>(GridMultiplier::minimumMultiplier, GridMultiplier::maximumMultiplier, ArsNovaUI::ValueFormat::editableDecimalPlaces);

    graphGridFormat->suffix    = "x";
    ornamentGridFormat->suffix = "x";

    ArsNovaUI::ValueEditor& graphGridEditor    = menu->addEditorRow("Grid spacing", std::move(graphGridFormat));
    ArsNovaUI::ValueEditor& ornamentGridEditor = menu->addEditorRow("Ornament grid spacing", std::move(ornamentGridFormat));

    graphGridEditor.bindEditor(graphDocument.canvasSettings, ValueTreeIdentifiers::GraphGridMultiplier);
    ornamentGridEditor.bindEditor(graphDocument.canvasSettings, ValueTreeIdentifiers::OrnamentGridMultiplier);

    const juce::Point<int> size = menu->narrowestSize();

    menu->setSize(size.x, size.y);

    return menu;
}

std::unique_ptr<juce::Component> SequenceTreeAudioProcessorEditor::makeOrnamentWindow()
{
    std::unique_ptr<OrnamentWindow> content = std::make_unique<OrnamentWindow>(lookAndFeel, audioProcessor.document.ornamentLibraries, audioProcessor.document.publishedLibraries,
                                                                               audioProcessor.document.canvasSettings, audioProcessor.document.ornamentUndoManager, commandManager);

    const juce::Point<int> size = content->narrowestSize();

    content->setSize(size.x, size.y);

    return content;
}
