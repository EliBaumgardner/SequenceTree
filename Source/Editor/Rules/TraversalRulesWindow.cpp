module SequenceTree.Editor;

TraversalRulesWindow::TraversalRulesWindow(KitUI::CustomLookAndFeel& lookAndFeel, PluginDocument& document, ActiveRulePublisher& activeRule, AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, KitUI::TerminalSession& terminalSession)
    : resizer           (KitUI::PanelResizer::Edge::Right),
      treePanel         (document.traversalRuleState, document.ruleUndoManager),
      bottomPanel       (document.traversalRuleState, activeRule, bridge, isPlaying, document.workspaceSync, terminalSession),
      tabBar            (document.ruleUndoManager),
      traversalRuleState(document.traversalRuleState),
      undoManager       (document.ruleUndoManager),
      activeRule        (activeRule),
      pageCheck         (activeRule.compiler)
{
    configureWindowComponents(lookAndFeel);

    sidePanel.addAndMakeVisible(panelTitle);
    sidePanel.addAndMakeVisible(treePanel);
    sidePanel.addAndMakeVisible(resizer);

    addAndMakeVisible(tabBar);
    addAndMakeVisible(sidePanel);
    addAndMakeVisible(pathBar);
    addAndMakeVisible(bottomPanel);

    setLookAndFeel(&lookAndFeel);

    syncWithRuleState();

    openRule(traversalRuleState.activeRuleId);
}

TraversalRulesWindow::~TraversalRulesWindow()
{
    cancelPendingUpdate();
}

void TraversalRulesWindow::paint(juce::Graphics& graphics)
{
    const KitUI::Theme& theme = KitUI::CustomLookAndFeel::get(*this);

    const juce::Font hintFont = theme.font(KitUI::Theme::FontStyle::Regular, KitUI::RowList::rowFontHeight);

    graphics.setColour(theme.surfaceColour);
    graphics.fillRect(getLocalBounds());

    if (viewed.page == nullptr) {
        graphics.setColour(theme.mutedTextColour);
        graphics.setFont(hintFont);
        graphics.drawFittedText("No rule open. Pick one in the Rules panel.", editorArea.reduced(KitUI::Theme::windowGutter), juce::Justification::centred, 2);
    }
}

void TraversalRulesWindow::paintOverChildren(juce::Graphics& graphics)
{
    const int separatorWidth  = 1;
    const int separatorX      = sidePanel.getRight() - separatorWidth;
    const int separatorTop    = sidePanel.getY();
    const int separatorHeight = sidePanel.getBottom() - separatorTop;
    const int borderHeight    = juce::roundToInt(KitUI::Theme::borderThickness);
    const int headerBorderY   = RuleTabBar::preferredHeight - borderHeight;

    graphics.setColour(KitUI::CustomLookAndFeel::get(*this).borderColour);
    graphics.fillRect(separatorX, separatorTop, separatorWidth, separatorHeight);
    graphics.fillRect(0, headerBorderY, sidePanel.getWidth(), borderHeight);
    graphics.drawRect(getLocalBounds(), borderHeight);
}

void TraversalRulesWindow::resized()
{
    const int resizerWidth   = KitUI::PanelResizer::thickness;
    const int availableWidth = getWidth() - minContentWidth;
    const int maxPanelWidth  = juce::jmax(resizerWidth, availableWidth);

    resizer.limits = { resizerWidth, maxPanelWidth };

    const int shownPanelWidth   = resizer.shownSize();
    const int panelContentWidth = juce::jmax(shownPanelWidth, minPanelWidth);
    const int drawerHeight      = bottomPanel.drawer.heightFor(getHeight());

    auto bounds = getLocalBounds();

    bottomPanel.setBounds(bounds.removeFromBottom(drawerHeight));
    sidePanel.setBounds(bounds.removeFromLeft(shownPanelWidth));

    const juce::Rectangle<int> barArea = bounds.withHeight(RuleTabBar::preferredHeight);

    auto side         = sidePanel.getLocalBounds();
    auto panelContent = side.withWidth(panelContentWidth).withTrimmedRight(resizerWidth);

    resizer.setBounds(side.removeFromRight(resizerWidth));
    panelTitle.setBounds(panelContent.withHeight(KitUI::Theme::barHeight).reduced(KitUI::Theme::windowGutter, 0));
    treePanel.setBounds(panelContent);
    tabBar.setBounds(barArea);

    tabBar.resized();

    bounds.removeFromTop(RuleTabBar::preferredHeight);

    pathBar.setBounds(bounds.removeFromTop(KitUI::PathBar::preferredHeight));

    editorArea = bounds;

    if (viewed.page != nullptr) {
        viewed.page->setBounds(bounds);
    }
}

void TraversalRulesWindow::openRule(int ruleId)
{
    const juce::ValueTree rule = traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId);

    const bool isOpen = std::ranges::find(tabBar.tabStrip.tabs, ruleId, &KitUI::TabBar::Tab::id) != tabBar.tabStrip.tabs.end();

    const RuleProperties properties(rule);

    if (! rule.isValid()) {
        return;
    }

    if (! isOpen) {
        tabBar.tabStrip.tabs.push_back({ ruleId, properties.ruleName, false });
    }

    viewRule(ruleId);
}

void TraversalRulesWindow::configureWindowComponents(KitUI::CustomLookAndFeel& lookAndFeel)
{
    resizer.panelSize                             = defaultPanelWidth;
    resizer.onResized                             = [this] { resized(); };
    pageCheck.onStarted                           = [this] { showCheckStarted(); };
    pageCheck.onFinished                          = [this](const auto& finished) { showCompilation(finished->input, finished->output); };
    bottomPanel.onScriptPublished                 = [this] { showPlayingRule(); };
    bottomPanel.drawer.onLayoutChanged            = [this] { resized(); };
    bottomPanel.errorLogPane.onNavigateToLocation = [this](ErrorLogPane::Location location) { goToLocation(location); };
    treePanel.treeView.onRuleOpened               = [this](int ruleId)   { openRule(ruleId); };
    treePanel.treeView.onRuleAdded                = [this](int folderId) { addRule(folderId); };
    treePanel.treeView.onRuleRemoved              = [this](int ruleId)   { removeRule(ruleId); };
    treePanel.treeView.onFolderRemoved            = [this](int folderId) { removeFolder(folderId); };
    treePanel.treeView.onRuleMadeLive             = [this](int ruleId)   { makeRuleLive(ruleId); };
    tabBar.tabStrip.onTabClicked                  = [this](int ruleId)   { viewRule(ruleId); };
    tabBar.tabStrip.onTabClosed                   = [this](int ruleId)   { closeTab(ruleId); };

    tabBar.transportPane.addButton(KitUI::IconLibrary::get().play, "Make this the live traversal rule", [this] {
        if (viewed.ruleId.has_value()) {
            makeRuleLive(*viewed.ruleId);
        }
    });


    panelTitle.setFont(lookAndFeel.font(KitUI::Theme::FontStyle::SemiBold, KitUI::Theme::labelFontHeight));
    panelTitle.setInterceptsMouseClicks(false, false);
    panelTitle.setText("Rules", juce::dontSendNotification);
}

void TraversalRulesWindow::addRule(int folderId)
{
    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    const juce::ValueTree rule = traversalRuleState.addRule(folderId, edit);

    const int ruleId = RuleProperties(rule).id;

    syncWithRuleState();

    openRule(ruleId);

    if (treePanel.isShowing()) {
        treePanel.treeView.beginRename(RuleItemKind::Rule, ruleId);
    }
}

void TraversalRulesWindow::removeRule(int ruleId)
{
    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    traversalRuleState.removeRule(ruleId, edit);

    syncWithRuleState();
}

void TraversalRulesWindow::removeFolder(int folderId)
{
    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    traversalRuleState.removeFolder(folderId, edit);

    syncWithRuleState();
}

void TraversalRulesWindow::makeRuleLive(int ruleId)
{
    traversalRuleState.activeRuleId.setValue(ruleId, JuceKit::Edit::untracked);

    if (playingRuleId() != ruleId) {
        openRule(ruleId);

        return;
    }

    compileViewedPage();
}

void TraversalRulesWindow::syncWithRuleState()
{
    TraversalRuleState& state = traversalRuleState;

    state.ensureDefaultRule();

    syncRulePages(state);

    bool viewedRuleRemoved = removeStalePages(state);

    treePanel.treeView.liveRuleId   = playingRuleId();
    treePanel.treeView.viewedRuleId = viewed.ruleId;

    treePanel.treeView.rebuild();

    if (viewedRuleRemoved && ! tabBar.tabStrip.tabs.empty()) {
        viewRule(tabBar.tabStrip.tabs.front().id);

        return;
    }

    if (viewedRuleRemoved) {
        openRule(state.activeRuleId);

        return;
    }

    refreshTabs();

    compileViewedPage();
}

void TraversalRulesWindow::showPlayingRule()
{
    const std::optional<int> playingId = playingRuleId();

    if (treePanel.treeView.liveRuleId == playingId) {
        return;
    }

    treePanel.treeView.liveRuleId = playingId;

    treePanel.treeView.rebuild();

    refreshTabs();
}

void TraversalRulesWindow::refreshTabs()
{
    const std::optional<int> liveRuleId = playingRuleId();

    for (KitUI::TabBar::Tab& tab : tabBar.tabStrip.tabs) {
        const RuleProperties rule(traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, tab.id));

        tab.name   = rule.ruleName;
        tab.marked = tab.id == liveRuleId;
    }

    tabBar.tabStrip.activeTabId = viewed.ruleId;

    tabBar.tabStrip.resized();
}

void TraversalRulesWindow::syncRulePages(TraversalRuleState& state)
{
    for (int i = 0; i < state.rules.getNumChildren(); ++i) {
        const juce::ValueTree rule = state.rules.getChild(i);

        const RuleProperties properties(rule);

        const int ruleId = RuleProperties(rule).id;

        const juce::String source = properties.ruleSource;

        const auto match = filePages.find(ruleId);

        if (match == filePages.end()) {
            createPage(ruleId, source);
        }
        else if (match->second->getDocument().getAllContent() != source) {
            const juce::ScopedValueSetter<bool> silence(match->second->suppressTextChanged, true);

            match->second->loadContent(source);
        }
    }
}

void TraversalRulesWindow::viewRule(int ruleId)
{
    const auto match = filePages.find(ruleId);

    if (match == filePages.end()) {
        return;
    }

    KitUI::FilePage* page = match->second.get();

    if (page != viewed.page) {
        if (viewed.page != nullptr) {
            removeChildComponent(viewed.page);
        }

        viewed = { .page = page, .ruleId = ruleId };

        bottomPanel.showCompileResult(ruleId, {}, {});

        addAndMakeVisible(page);

        resized();
    }

    treePanel.treeView.viewedRuleId = ruleId;

    treePanel.treeView.revealRule(ruleId);

    refreshTabs();

    compileViewedPage();
}

void TraversalRulesWindow::closeTab(int ruleId)
{
    const auto tab = std::ranges::find(tabBar.tabStrip.tabs, ruleId, &KitUI::TabBar::Tab::id);

    const int index = static_cast<int>(std::distance(tabBar.tabStrip.tabs.begin(), tab));

    if (tab == tabBar.tabStrip.tabs.end()) {
        return;
    }

    tabBar.tabStrip.tabs.erase(tab);

    if (ruleId != viewed.ruleId) {
        refreshTabs();

        return;
    }

    if (! tabBar.tabStrip.tabs.empty()) {
        const int lastTab = static_cast<int>(tabBar.tabStrip.tabs.size()) - 1;

        const std::size_t nextTab = static_cast<std::size_t>(juce::jmin(index, lastTab));

        viewRule(tabBar.tabStrip.tabs[nextTab].id);

        return;
    }

    removeChildComponent(viewed.page);

    viewed = {};

    treePanel.treeView.viewedRuleId.reset();

    treePanel.treeView.rebuild();

    refreshTabs();

    compileViewedPage();

    repaint();
}

void TraversalRulesWindow::createPage(int ruleId, const juce::String& source)
{
    auto page = std::make_unique<KitUI::FilePage>(KitUI::CustomLookAndFeel::get(*this));

    KitUI::FilePage* createdPage = page.get();

    page->loadContent(source);

    page->onTextChanged = [this, ruleId, createdPage] {
        const juce::String source   = createdPage->getDocument().getAllContent();
        const juce::String stepName = "Typed in rule " + juce::String(ruleId);

        const juce::uint32 now     = juce::Time::getMillisecondCounter();
        const juce::uint32 pauseMs = JuceKit::LatestJob<RuleText, ScriptCompileResult>::pauseMs;

        const bool continuesStep = undoManager.getCurrentTransactionName() == stepName && now - lastTypedMs < pauseMs;

        JuceKit::Edit edit = JuceKit::Edit::join(undoManager);

        if (! continuesStep) {
            edit = JuceKit::Edit::begin(undoManager, stepName);
        }

        lastTypedMs = now;

        traversalRuleState.setRuleSource(ruleId, source, edit);
    };

    page->onCaretMoved = [this, createdPage] {
        if (createdPage == viewed.page) {
            showCaretPosition();
        }
    };

    filePages.emplace(ruleId, std::move(page));
}

void TraversalRulesWindow::showChangedSource(KitUI::FilePage& page, const juce::String& source)
{
    const juce::String shown = page.getDocument().getAllContent();

    const juce::ScopedValueSetter<bool> silence(page.suppressTextChanged, true);

    juce::String::CharPointerType shownText  = shown.getCharPointer();
    juce::String::CharPointerType sourceText = source.getCharPointer();

    int changeStart = 0;

    while (! shownText.isEmpty() && shownText.getAndAdvance() == sourceText.getAndAdvance()) {
        ++changeStart;
    }

    page.loadContent(source);

    const juce::CodeDocument::Position changedPlace(page.getDocument(), changeStart);

    page.moveCaretTo(changedPlace, false);
}

void TraversalRulesWindow::compileViewedPage()
{
    if (viewed.page == nullptr || ! viewed.ruleId.has_value()) {
        pageCheck.cancel();

        bottomPanel.showStatus({}, KitUI::BottomDrawer::StatusTone::Neutral);

        bottomPanel.showCompileResult(std::nullopt, {}, {});

        showCaretPosition();

        return;
    }

    pageCheck.run({ *viewed.ruleId, viewed.page->getDocument().getAllContent() });
}

void TraversalRulesWindow::showCheckStarted()
{
    if (viewed.page == nullptr) {
        return;
    }

    viewed.page->errorLines.clear();

    viewed.page->repaint();

    bottomPanel.showStatus("Checking rule", KitUI::BottomDrawer::StatusTone::Neutral);

    showCaretPosition();
}

void TraversalRulesWindow::showCompilation(const RuleText& rule, const ScriptCompileResult& result)
{
    if (viewed.page == nullptr || viewed.ruleId != rule.ruleId || viewed.page->getDocument().getAllContent() != rule.source) {
        return;
    }

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        const int errorLineIndex = diagnostic.line - 1;

        if (diagnostic.severity == ScriptDiagnostic::Severity::Error) {
            viewed.page->errorLines.push_back(errorLineIndex);
        }
    }

    viewed.page->repaint();

    if (! result.outline.className.empty() || ! result.outline.entries.empty()) {
        viewed.outline = result.outline;
    }

    showCaretPosition();

    showCompileStatus(rule.ruleId, result);
}

void TraversalRulesWindow::showCompileStatus(int ruleId, const ScriptCompileResult& result)
{
    const RuleProperties properties(traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId));

    const bool isLiveRule      = traversalRuleState.activeRuleId == ruleId;
    const bool anotherIsPlayed = isLiveRule && playingRuleId() != ruleId;

    const auto isError = [] (const ScriptDiagnostic& diagnostic) { return diagnostic.severity == ScriptDiagnostic::Severity::Error; };

    const int bytecodeTotal = static_cast<int>(result.bytecode.size());
    const int errorTotal    = static_cast<int>(std::ranges::count_if(result.diagnostics, isError));

    const juce::String bytecodeSize = juce::String(bytecodeTotal);

    juce::String errorText = "1 error";

    if (errorTotal > 1) {
        errorText = juce::String(errorTotal) + " errors";
    }

    if (anotherIsPlayed) {
        errorText += " - the rule that played before keeps playing";
    }

    bottomPanel.showCompileResult(ruleId, properties.ruleName, result.diagnostics);

    if (errorTotal > 0) {
        bottomPanel.showStatus(errorText, KitUI::BottomDrawer::StatusTone::Error);

        return;
    }

    if (! isLiveRule) {
        bottomPanel.showStatus("compiled to " + bytecodeSize + " bytes - press play to make this the live rule", KitUI::BottomDrawer::StatusTone::Success);

        return;
    }

    bottomPanel.showStatus("compiled to " + bytecodeSize + " bytes - live", KitUI::BottomDrawer::StatusTone::Success);
}

void TraversalRulesWindow::showCaretPosition()
{
    juce::StringArray segments;

    juce::String caretText;

    std::optional<std::size_t> entry;

    if (viewed.ruleId.has_value()) {
        segments = traversalRuleState.pathOf(*viewed.ruleId);
    }

    if (viewed.page != nullptr) {
        const juce::CodeDocument::Position caret = viewed.page->getCaretPos();

        const int lineNumber   = caret.getLineNumber() + 1;
        const int columnNumber = caret.getIndexInLine() + 1;

        entry     = outlineEntryAt(lineNumber);
        caretText = "Ln " + juce::String(lineNumber) + ", Col " + juce::String(columnNumber);
    }

    if (viewed.page != nullptr && ! viewed.outline.className.empty()) {
        segments.add(juce::String(viewed.outline.className));
    }

    if (entry.has_value()) {
        segments.add(juce::String(viewed.outline.entries[*entry].name));
    }

    pathBar.segments             = segments;
    bottomPanel.drawer.caretText = caretText;

    pathBar.repaint();
    bottomPanel.drawer.repaint();
}

void TraversalRulesWindow::goToLocation(ErrorLogPane::Location location)
{
    const int lineIndex   = location.line - 1;
    const int columnIndex = location.column - 1;

    if (location.ruleId.has_value() && location.ruleId != viewed.ruleId) {
        openRule(*location.ruleId);
    }

    if (viewed.page == nullptr || viewed.ruleId != location.ruleId) {
        return;
    }

    const juce::CodeDocument::Position position(viewed.page->getDocument(), lineIndex, columnIndex);

    viewed.page->moveCaretTo(position, false);
    viewed.page->scrollToKeepCaretOnScreen();
    if (viewed.page->isShowing()) {
        viewed.page->grabKeyboardFocus();
    }
}

void TraversalRulesWindow::handleAsyncUpdate()
{
    syncWithRuleState();
}

void TraversalRulesWindow::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    triggerAsyncUpdate();
}

void TraversalRulesWindow::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex)
{
    triggerAsyncUpdate();
}

void TraversalRulesWindow::valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)
{
    triggerAsyncUpdate();
}

void TraversalRulesWindow::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const RuleProperties rule(tree);

    const int ruleId = rule.id;

    const juce::String source = rule.ruleSource;

    const auto match = filePages.find(ruleId);

    if (property != ValueTreeIdentifiers::RuleSource) {
        triggerAsyncUpdate();

        return;
    }

    if (match != filePages.end() && match->second->getDocument().getAllContent() != source) {
        showChangedSource(*match->second, source);
    }

    if (ruleId == viewed.ruleId) {
        pageCheck.runAfterPause({ ruleId, source });
    }
}

std::optional<int> TraversalRulesWindow::playingRuleId() const
{
    const Snapshot* const published = activeRule.snapshots.handOff.published.get();

    if (published == nullptr || published->scriptRuleId == TraversalInfo::noActiveRuleId) {
        return std::nullopt;
    }

    return published->scriptRuleId;
}

std::optional<std::size_t> TraversalRulesWindow::outlineEntryAt(int line) const
{
    std::optional<std::size_t> found;

    for (std::size_t index = 0; index < viewed.outline.entries.size(); ++index) {
        if (viewed.outline.entries[index].line <= line) {
            found = index;
        }
    }

    return found;
}

bool TraversalRulesWindow::removeStalePages(TraversalRuleState& state)
{
    bool viewedRuleRemoved = false;

    for (auto page = filePages.begin(); page != filePages.end(); ) {
        const int ruleId = page->first;

        if (state.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, ruleId).isValid()) {
            ++page;

            continue;
        }

        if (viewed.page == page->second.get()) {
            removeChildComponent(viewed.page);

            viewed            = {};
            viewedRuleRemoved = true;
        }

        std::erase_if(tabBar.tabStrip.tabs, [ruleId](const KitUI::TabBar::Tab& tab) { return tab.id == ruleId; });

        page = filePages.erase(page);
    }
    return viewedRuleRemoved;
}
