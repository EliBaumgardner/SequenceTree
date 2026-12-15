#include "Processor/PluginProcessor.h"
#include "PluginEditor.h"
#include <ArsNovaUI/OwnedWindows.h>
#include <ArsNovaUI/Canvas/GridMultiplier.h>
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Editor/Ornaments/OrnamentWindow.h"
#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

juce::AudioProcessorEditor* SequenceTreeAudioProcessor::createEditor()
{
    return new SequenceTreeAudioProcessorEditor (*this);
}

SequenceTreeAudioProcessorEditor::SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor& p)
    : AudioProcessorEditor  (p),
      workspace             (p, lookAndFeel),
      audioProcessor        (p),
      nodeLimitWarning      (p.document.graphState, workspace),
      droppedNotesWarning   (p.bridge, p.playback.isPlaying, workspace),
      commandManager        (p, workspace.titleBar, workspace.nodeCanvas, workspace.port, workspace.nodeController.selectionGestures),
      traversalRulesLauncher("Traversal Rules", [this]() { return makeRulesWindow(); }),
      settingsLauncher      ("Settings", [this]() { return makeSettingsMenu(); }),
      ornamentLauncher      ("Ornaments", [this]() { return makeOrnamentWindow(); })
{
    loadInterfaceSettings();

    setLookAndFeel(&lookAndFeel);

    scaledView = std::make_unique<ArsNovaUI::ScaledView>(workspace, *interfaceSettings);

    wireCallbacks();

    audioProcessor.applyRestoredState();

    workspace.nodeCanvas.rebuildFromNodeMap(audioProcessor.document.graphState.nodeMap);

    audioProcessor.onStateRestored = [this]() {
        workspace.nodeCanvas.rebuildFromNodeMap(audioProcessor.document.graphState.nodeMap);
    };

    workspace.titleBar.applyPlaybackState(audioProcessor.playback.isPlaying.load());

    workspace.nodeCanvas.addMouseListener(&workspace.nodeController, true);

    audioProcessor.document.graphState.nodeMap.addListener(&workspace.nodeCanvas.treeListener);

    addAndMakeVisible(*scaledView);

    configureWindowSize();

    audioCommandFrames = juce::VBlankAttachment(this, [this](double) {
        lookAndFeel.frostedBackdropStale = true;

        if (audioProcessor.playback.playbackStateChanged.exchange(false)) {
            workspace.titleBar.applyPlaybackState(audioProcessor.playback.isPlaying.load());
        }

        if (audioProcessor.bridge.hasPendingCommands() || !workspace.nodeCanvas.asyncUpdates.empty()) {
            workspace.nodeCanvas.handleAsyncUpdate();
        }
    });
}

SequenceTreeAudioProcessorEditor::~SequenceTreeAudioProcessorEditor()
{
    audioProcessor.onStateRestored = {};

    ArsNovaUI::OwnedWindows::release(traversalRulesLauncher);
    ArsNovaUI::OwnedWindows::release(settingsLauncher);
    ArsNovaUI::OwnedWindows::release(ornamentLauncher);

    if (keyListenerTarget != nullptr) {
        keyListenerTarget->removeKeyListener(commandManager.getKeyMappings());
    }

    workspace.nodeCanvas.removeMouseListener(&workspace.nodeController);

    audioProcessor.document.graphState.nodeMap.removeListener(&workspace.nodeCanvas.treeListener);

    setLookAndFeel(nullptr);
}

void SequenceTreeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll(lookAndFeel.windowColour);
}

void SequenceTreeAudioProcessorEditor::resized()
{
    scaledView->setBounds(getLocalBounds());

    workspace.layout();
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

void SequenceTreeAudioProcessorEditor::modifierKeysChanged(const juce::ModifierKeys& modifiers)
{
    const juce::Point<float> releasedCursor;

    juce::AudioProcessorEditor::modifierKeysChanged(modifiers);

    if (modifiers.isCtrlDown()) {
        return;
    }

    workspace.nodeController.durationArrowGestures.updateHover(releasedCursor, false);
}

void SequenceTreeAudioProcessorEditor::configureWindowSize()
{
    scaledView->onZoomChanged = [this]() {
        const float zoom      = scaledView->zoom;
        const float zoomRatio = scaledView->previousZoom / zoom;

        const float rescaledZoom = workspace.port.view.zoom * zoomRatio;

        const juce::Point<float> zoomOrigin = -workspace.port.getPosition().toFloat();

        juce::Component* const window = getTopLevelComponent();
        const juce::Rectangle<int> screenBounds = window->getScreenBounds();

        const juce::Displays& displays = juce::Desktop::getInstance().getDisplays();

        const juce::Displays::Display* const display = displays.getDisplayForRect(screenBounds);

        workspace.menuWidth = juce::roundToInt(workspace.menuWidth * zoomRatio);

        workspace.port.setZoom(rescaledZoom, zoomOrigin);

        updateResizeLimits();

        resized();

        if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && display != nullptr) {
            window->setBounds(window->getBounds().constrainedWithin(display->userArea));
        }
    };

    setResizable(true, false);
    setSize(seedWidth, seedHeight);

    const int barsWidth = juce::jmax(workspace.titleBar.narrowestWidth(), workspace.bottomBar.narrowestWidth());

    const int minimumContentWidth  = ArsNovaUI::Theme::windowGutter * horizontalGutterCount + workspace.minimumMenuWidth + barsWidth;
    const int minimumContentHeight = ArsNovaUI::Theme::windowGutter * verticalGutterCount + workspace.menuArea.narrowestHeight();

    scaledView->minimumContentSize = { minimumContentWidth, minimumContentHeight };

    scaledView->onZoomChanged();

    const int openingWidth  = juce::roundToInt(getConstrainer()->getMinimumWidth() * openingScale);
    const int openingHeight = juce::roundToInt(getConstrainer()->getMinimumHeight() * openingScale);

    setSize(openingWidth, openingHeight);
}

void SequenceTreeAudioProcessorEditor::updateResizeLimits()
{
    const int barsWidth       = juce::jmax(workspace.titleBar.narrowestWidth(), workspace.bottomBar.narrowestWidth());
    const int menuColumnWidth = juce::jmax(workspace.menuWidth, workspace.minimumMenuWidth);

    scaledView->minimumContentSize.x = ArsNovaUI::Theme::windowGutter * horizontalGutterCount + menuColumnWidth + barsWidth;

    const juce::Point<int> minimumWindowSize = scaledView->scaledMinimumSize();

    setResizeLimits(minimumWindowSize.x, minimumWindowSize.y, maximumWindowSide, maximumWindowSide);

    if (getWidth() < getConstrainer()->getMinimumWidth()) {
        setSize(getConstrainer()->getMinimumWidth(), getHeight());
    }
}

void SequenceTreeAudioProcessorEditor::wireCallbacks()
{
    settingsLauncher.openingScale = ArsNovaUI::SettingsMenu::openingScale;
    ornamentLauncher.openingScale = OrnamentWindow::openingScale;

    workspace.menuArea.onSettingsClicked = [this]() { ArsNovaUI::OwnedWindows::show(settingsLauncher, workspace.menuArea); };
    workspace.menuArea.onRulesOpened     = [this]() { ArsNovaUI::OwnedWindows::show(traversalRulesLauncher, workspace.menuArea); };
    traversalRulesLauncher.onClosed      = [this]() { workspace.menuArea.setRulesSelected(false); };

    workspace.menuArea.onRulesClosed = [this]() {
        if (traversalRulesLauncher.window != nullptr) {
            ArsNovaUI::OwnedWindows::release(traversalRulesLauncher);

            traversalRulesLauncher.window->setVisible(false);
        }
    };

    workspace.bottomBar.ornamentPane.onWindowRequested = [this]() { ArsNovaUI::OwnedWindows::show(ornamentLauncher, workspace.bottomBar); };

    workspace.menuArea.resizer.onWidthDragged = [this](int newWidth) {
        workspace.menuWidth = newWidth;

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

    const auto settingsFile = PluginDocument::applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Interface.settings");

    interfaceSettings = std::make_unique<juce::PropertiesFile>(settingsFile, interfaceSettingsOptions);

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
    GraphDocument& graphDocument = workspace.graphDocument;

    std::unique_ptr<ArsNovaUI::SettingsMenu> menu = std::make_unique<ArsNovaUI::SettingsMenu>(lookAndFeel, *scaledView,
                                                                                          audioProcessor.document.colourPresets, graphDocument.undoManager);

    std::unique_ptr<ArsNovaUI::NumberFormat> graphGridFormat    = std::make_unique<ArsNovaUI::NumberFormat>(ArsNovaUI::GridMultiplier::minimumMultiplier, ArsNovaUI::GridMultiplier::maximumMultiplier, ArsNovaUI::ValueFormat::editableDecimalPlaces);
    std::unique_ptr<ArsNovaUI::NumberFormat> ornamentGridFormat = std::make_unique<ArsNovaUI::NumberFormat>(ArsNovaUI::GridMultiplier::minimumMultiplier, ArsNovaUI::GridMultiplier::maximumMultiplier, ArsNovaUI::ValueFormat::editableDecimalPlaces);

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
