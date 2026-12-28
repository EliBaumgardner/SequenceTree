module SequenceTree.Editor;

SequenceTreeAudioProcessorEditor::SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor& p, KitUI::TerminalSession& projectTerminal)
    : AudioProcessorEditor  (p),
      workspace             (p, lookAndFeel),
      audioProcessor        (p),
      projectTerminal       (projectTerminal),
      playbackWarnings      (p.bridge, p.activeRule, p.refusedStateNotice, p.playback.isPlaying, workspace),
      commandManager        (p, workspace),
      traversalRulesLauncher("Traversal Rules", [this]() { return makeRulesWindow   (); }),
      settingsLauncher      ("Settings",        [this]() { return makeSettingsMenu  (); }),
      ornamentLauncher      ("Ornaments",       [this]() { return makeOrnamentWindow(); })
{
    loadInterfaceSettings();

    setLookAndFeel(&lookAndFeel);

    scaledView = std::make_unique<KitUI::ScaledView>(workspace, *interfaceSettings);

    wireCallbacks();

    audioProcessor.applyRestoredState();

    workspace.nodeCanvas.rebuildFromNodeMap(audioProcessor.document.graphState.nodeMap);

    audioProcessor.onStateRestored = [this]() {
        workspace.nodeCanvas.rebuildFromNodeMap(audioProcessor.document.graphState.nodeMap);
    };

    workspace.applyPlaybackState(audioProcessor.playback.isPlaying.load());

    workspace.nodeCanvas.addMouseListener(&workspace.nodeController, true);

    nodeMapWatcher.emplace(workspace.nodeCanvas.treeListener, audioProcessor.document.graphState.nodeMap);

    addAndMakeVisible(*scaledView);

    configureWindowSize();

    audioCommandFrames = juce::VBlankAttachment(this, [this](double) {
        lookAndFeel.frostedGlass.backdropStale = true;

        workspace.transportControls.showParameters();

        if (audioProcessor.playback.playbackStateChanged.exchange(false)) {
            workspace.applyPlaybackState(audioProcessor.playback.isPlaying.load());
        }

        if (audioProcessor.bridge.hasPendingCommands() || !workspace.nodeCanvas.asyncUpdates.empty()) {
            workspace.nodeCanvas.handleAsyncUpdate();
        }
    });
}

SequenceTreeAudioProcessorEditor::~SequenceTreeAudioProcessorEditor()
{
    audioProcessor.onStateRestored = {};

    KitUI::OwnedWindows::release(traversalRulesLauncher);
    KitUI::OwnedWindows::release(settingsLauncher);
    KitUI::OwnedWindows::release(ornamentLauncher);

    if (keyListenerTarget != nullptr) {
        keyListenerTarget->removeKeyListener(commandManager.getKeyMappings());
    }

    workspace.nodeCanvas.removeMouseListener(&workspace.nodeController);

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

        KitUI::PanelResizer& menuResizer = workspace.menuArea.resizer;

        menuResizer.panelSize = juce::roundToInt(menuResizer.shownSize() * zoomRatio);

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

    const int minimumContentWidth  = KitUI::Theme::windowGutter * horizontalGutterCount + MenuArea::narrowestWidth + barsWidth;
    const int minimumContentHeight = KitUI::Theme::windowGutter * verticalGutterCount + workspace.menuArea.narrowestHeight();

    scaledView->minimumContentSize = { minimumContentWidth, minimumContentHeight };

    scaledView->onZoomChanged();

    const int openingWidth  = juce::roundToInt(getConstrainer()->getMinimumWidth() * openingScale);
    const int openingHeight = juce::roundToInt(getConstrainer()->getMinimumHeight() * openingScale);

    setSize(openingWidth, openingHeight);
}

void SequenceTreeAudioProcessorEditor::updateResizeLimits()
{
    const int barsWidth = juce::jmax(workspace.titleBar.narrowestWidth(), workspace.bottomBar.narrowestWidth());

    scaledView->minimumContentSize.x = KitUI::Theme::windowGutter * horizontalGutterCount + workspace.menuArea.resizer.shownSize() + barsWidth;

    const juce::Point<int> minimumWindowSize = scaledView->scaledMinimumSize();

    setResizeLimits(minimumWindowSize.x, minimumWindowSize.y, maximumWindowSide, maximumWindowSide);

    if (getWidth() < getConstrainer()->getMinimumWidth()) {
        setSize(getConstrainer()->getMinimumWidth(), getHeight());
    }
}

void SequenceTreeAudioProcessorEditor::wireCallbacks()
{
    settingsLauncher.openingScale = KitUI::SettingsMenu::openingScale;
    ornamentLauncher.openingScale = OrnamentWindow::openingScale;

    workspace.menuArea.onSettingsClicked = [this]() { KitUI::OwnedWindows::show(settingsLauncher, workspace.menuArea); };
    workspace.menuArea.onRulesOpened     = [this]() { KitUI::OwnedWindows::show(traversalRulesLauncher, workspace.menuArea); };
    traversalRulesLauncher.onClosed      = [this]() { workspace.menuArea.setRulesSelected(false); };

    workspace.menuArea.onRulesClosed = [this]() {
        if (traversalRulesLauncher.window != nullptr) {
            KitUI::OwnedWindows::release(traversalRulesLauncher);

            traversalRulesLauncher.window->setVisible(false);
        }
    };

    workspace.bottomBar.ornamentPane.onWindowRequested = [this]() { KitUI::OwnedWindows::show(ornamentLauncher, workspace.bottomBar); };

    workspace.menuArea.resizer.onResized = [this]() {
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

    const auto settingsFile = audioProcessor.document.patchFiles.settingsFolder.getChildFile("Interface.settings");

    interfaceSettings = std::make_unique<juce::PropertiesFile>(settingsFile, interfaceSettingsOptions);

    if (interfaceSettings->containsKey(JuceKit::InterfaceIdentifiers::ThemeColour.toString())) {
        const juce::String savedThemeColour = interfaceSettings->getValue(JuceKit::InterfaceIdentifiers::ThemeColour.toString());

        lookAndFeel.applyThemeColour(juce::Colour::fromString(savedThemeColour));
    }
}

std::unique_ptr<juce::Component> SequenceTreeAudioProcessorEditor::makeRulesWindow()
{
    std::unique_ptr<TraversalRulesWindow> content = std::make_unique<TraversalRulesWindow>(lookAndFeel, audioProcessor.document, audioProcessor.activeRule, audioProcessor.bridge, audioProcessor.playback.isPlaying, projectTerminal);

    content->setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

    return content;
}

std::unique_ptr<juce::Component> SequenceTreeAudioProcessorEditor::makeSettingsMenu()
{
    GraphDocument& graphDocument = workspace.graphDocument;

    std::unique_ptr<KitUI::SettingsMenu> menu = std::make_unique<KitUI::SettingsMenu>(lookAndFeel, *scaledView,
                                                                                          audioProcessor.document.colourPresets, graphDocument.undoManager);

    const KitUI::NumberRange gridRange { .minimum = CanvasSettingsProperties::minimumGridMultiplier, .maximum = CanvasSettingsProperties::maximumGridMultiplier,
                                         .decimalPlaces = KitUI::ValueFormat::editableDecimalPlaces, .suffix = "x" };

    KitUI::ValueEditor& graphGridEditor    = menu->addNumberRow("Grid spacing", gridRange);
    KitUI::ValueEditor& ornamentGridEditor = menu->addNumberRow("Ornament grid spacing", gridRange);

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
