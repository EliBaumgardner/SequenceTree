module;

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

TraversalRulesWindow::TraversalRulesWindow(ArsNovaUI::CustomLookAndFeel& lookAndFeel, PluginDocument& document, AudioSnapshotPublisher& snapshots, AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, ArsNovaUI::TerminalSession& terminalSession)
    : resizer           (ArsNovaUI::PanelResizer::Edge::Right),
      treePanel         (document.traversalRuleState, document.undoManager),
      bottomPanel       (document.traversalRuleState, snapshots, bridge, isPlaying, document.workspaceSync, terminalSession),
      traversalRuleState(document.traversalRuleState),
      undoManager       (document.undoManager),
      snapshots         (snapshots)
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

    traversalRuleState.rules.  addListener(this);
    traversalRuleState.folders.addListener(this);

    syncWithRuleState();

    openRule(traversalRuleState.activeRuleId);
}

TraversalRulesWindow::~TraversalRulesWindow()
{
    stopTimer();

    cancelPendingUpdate();

    traversalRuleState.rules.removeListener(this);
    traversalRuleState.folders.removeListener(this);
}

void TraversalRulesWindow::paint(juce::Graphics& graphics)
{
    const ArsNovaUI::Theme& theme = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::Font hintFont = theme.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::RowList::rowFontHeight);

    graphics.setColour(theme.surfaceColour);
    graphics.fillRect(getLocalBounds());

    if (viewed.page == nullptr) {
        graphics.setColour(theme.mutedTextColour);
        graphics.setFont(hintFont);
        graphics.drawFittedText("No rule open. Pick one in the Rules panel.", editorArea.reduced(ArsNovaUI::Theme::windowGutter), juce::Justification::centred, 2);
    }
}

void TraversalRulesWindow::paintOverChildren(juce::Graphics& graphics)
{
    const int separatorWidth  = 1;
    const int separatorX      = sidePanel.getRight() - separatorWidth;
    const int separatorTop    = sidePanel.getY();
    const int separatorHeight = sidePanel.getBottom() - separatorTop;
    const int borderHeight    = juce::roundToInt(ArsNovaUI::Theme::borderThickness);
    const int headerBorderY   = RuleTabBar::preferredHeight - borderHeight;

    graphics.setColour(ArsNovaUI::CustomLookAndFeel::get(*this).borderColour);
    graphics.fillRect(separatorX, separatorTop, separatorWidth, separatorHeight);
    graphics.fillRect(0, headerBorderY, sidePanel.getWidth(), borderHeight);
    graphics.drawRect(getLocalBounds(), borderHeight);
}

void TraversalRulesWindow::resized()
{
    const int resizerWidth      = juce::roundToInt(ArsNovaUI::Theme::barHeight * resizerWidthRatio);
    const int shownPanelWidth   = clampPanelWidth(panelWidth);
    const int panelContentWidth = juce::jmax(shownPanelWidth, minPanelWidth);
    const int drawerHeight      = bottomPanel.drawer.heightFor(getHeight());

    auto bounds = getLocalBounds();

    bottomPanel.setBounds(bounds.removeFromBottom(drawerHeight));
    sidePanel.setBounds(bounds.removeFromLeft(shownPanelWidth));

    const juce::Rectangle<int> barArea = bounds.withHeight(RuleTabBar::preferredHeight);

    auto side         = sidePanel.getLocalBounds();
    auto panelContent = side.withWidth(panelContentWidth).withTrimmedRight(resizerWidth);

    resizer.setBounds(side.removeFromRight(resizerWidth));
    panelTitle.setBounds(panelContent.withHeight(ArsNovaUI::Theme::barHeight).reduced(ArsNovaUI::Theme::windowGutter, 0));
    treePanel.setBounds(panelContent);
    tabBar.setBounds(barArea);

    tabBar.resized();

    bounds.removeFromTop(RuleTabBar::preferredHeight);

    pathBar.setBounds(bounds.removeFromTop(ArsNovaUI::PathBar::preferredHeight));

    editorArea = bounds;

    if (viewed.page != nullptr) {
        viewed.page->setBounds(bounds);
    }
}

void TraversalRulesWindow::openRule(int ruleId)
{
    const juce::ValueTree rule = traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, ruleId);

    const bool isOpen = std::ranges::find(tabBar.tabStrip.tabs, ruleId, &ArsNovaUI::TabBar::Tab::id) != tabBar.tabStrip.tabs.end();

    const RuleProperties properties(rule);

    if (! rule.isValid()) {
        return;
    }

    if (! isOpen) {
        tabBar.tabStrip.tabs.push_back({ ruleId, properties.ruleName, false });
    }

    viewRule(ruleId);
}

void TraversalRulesWindow::configureWindowComponents(ArsNovaUI::CustomLookAndFeel& lookAndFeel)
{
    resizer.onWidthDragged                        = [this](int newWidth) { setPanelWidth(newWidth); };
    bottomPanel.drawer.onLayoutChanged            = [this] { resized(); };
    bottomPanel.errorLogPane.onNavigateToLocation = [this](ErrorLogPane::Location location) { goToLocation(location); };
    treePanel.treeView.onRuleOpened               = [this](int ruleId)   { openRule(ruleId); };
    treePanel.treeView.onRuleAdded                = [this](int folderId) { addRule(folderId); };
    treePanel.treeView.onRuleRemoved              = [this](int ruleId)   { removeRule(ruleId); };
    treePanel.treeView.onFolderRemoved            = [this](int folderId) { removeFolder(folderId); };
    treePanel.treeView.onRuleMadeLive             = [this](int ruleId)   { makeRuleLive(ruleId); };
    tabBar.tabStrip.onTabClicked                  = [this](int ruleId)   { viewRule(ruleId); };
    tabBar.tabStrip.onTabClosed                   = [this](int ruleId)   { closeTab(ruleId); };

    tabBar.transportPane.addButton(ArsNovaUI::IconLibrary::get().play, "Make this the live traversal rule", [this] { makeRuleLive(viewed.ruleId); });

    tabBar.undoRedoPane.addButton(ArsNovaUI::IconLibrary::get().undo, "Undo", [this] {
        if (viewed.page != nullptr) {
            viewed.page->juce::CodeEditorComponent::undo();
        }
    });

    tabBar.undoRedoPane.addButton(ArsNovaUI::IconLibrary::get().redo, "Redo", [this] {
        if (viewed.page != nullptr) {
            viewed.page->juce::CodeEditorComponent::redo();
        }
    });

    panelTitle.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::SemiBold, ArsNovaUI::Theme::labelFontHeight));
    panelTitle.setInterceptsMouseClicks(false, false);
    panelTitle.setText("Rules", juce::dontSendNotification);
}

void TraversalRulesWindow::addRule(int folderId)
{
    undoManager.beginNewTransaction();

    const juce::ValueTree rule = traversalRuleState.addRule(folderId, &undoManager);

    const int ruleId = rule.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    syncWithRuleState();

    openRule(ruleId);

    if (treePanel.isShowing()) {
        treePanel.treeView.beginRename(RuleItemKind::Rule, ruleId);
    }
}

void TraversalRulesWindow::removeRule(int ruleId)
{
    undoManager.beginNewTransaction();

    traversalRuleState.removeRule(ruleId, &undoManager);

    syncWithRuleState();
}

void TraversalRulesWindow::removeFolder(int folderId)
{
    undoManager.beginNewTransaction();

    traversalRuleState.removeFolder(folderId, &undoManager);

    syncWithRuleState();
}

void TraversalRulesWindow::makeRuleLive(int ruleId)
{
    if (ruleId < 0) {
        return;
    }

    traversalRuleState.activeRuleId.setValue(ruleId, nullptr);

    compileViewedPage();
}

void TraversalRulesWindow::syncWithRuleState()
{
    TraversalRuleState& state = traversalRuleState;

    state.ensureDefaultRule();

    syncRulePages(state);

    bool viewedRuleRemoved = removeStalePages(state);

    treePanel.treeView.liveRuleId   = state.activeRuleId;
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

void TraversalRulesWindow::refreshTabs()
{
    const int liveRuleId = traversalRuleState.activeRuleId;

    for (ArsNovaUI::TabBar::Tab& tab : tabBar.tabStrip.tabs) {
        const RuleProperties rule(traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, tab.id));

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

        const int ruleId = rule.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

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

    ArsNovaUI::FilePage* page = match->second.get();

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
    const auto tab = std::ranges::find(tabBar.tabStrip.tabs, ruleId, &ArsNovaUI::TabBar::Tab::id);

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

        const size_t nextTab = static_cast<size_t>(juce::jmin(index, lastTab));

        viewRule(tabBar.tabStrip.tabs[nextTab].id);

        return;
    }

    removeChildComponent(viewed.page);

    viewed                          = {};
    treePanel.treeView.viewedRuleId = -1;

    treePanel.treeView.rebuild();

    refreshTabs();

    compileViewedPage();

    repaint();
}

void TraversalRulesWindow::createPage(int ruleId, const juce::String& source)
{
    auto page = std::make_unique<ArsNovaUI::FilePage>(ArsNovaUI::CustomLookAndFeel::get(*this));

    ArsNovaUI::FilePage* createdPage = page.get();

    page->loadContent(source);

    page->onTextChanged = [this, ruleId, createdPage] {
        const juce::String source = createdPage->getDocument().getAllContent();

        traversalRuleState.setRuleSource(ruleId, source, nullptr);
    };

    page->onCaretMoved = [this, createdPage] {
        if (createdPage == viewed.page) {
            showCaretPosition();
        }
    };

    filePages.emplace(ruleId, std::move(page));
}

void TraversalRulesWindow::compileViewedPage()
{
    stopTimer();

    if (viewed.page == nullptr || viewed.ruleId < 0) {
        bottomPanel.showStatus({}, ArsNovaUI::BottomDrawer::StatusTone::Neutral);

        bottomPanel.showCompileResult(-1, {}, {});

        showCaretPosition();

        return;
    }

    const juce::String source = viewed.page->getDocument().getAllContent();

    viewed.compilation = snapshots.requestCompilation(viewed.ruleId, source);

    viewed.page->errorLines.clear();

    viewed.page->repaint();

    bottomPanel.showStatus("Checking rule", ArsNovaUI::BottomDrawer::StatusTone::Neutral);

    showCaretPosition();

    startTimer(AudioSnapshotPublisher::resultPollMs);
}

void TraversalRulesWindow::timerCallback()
{
    if (viewed.compilation == nullptr) {
        compileViewedPage();

        return;
    }

    if (!viewed.compilation->ready.load(std::memory_order_acquire)) {
        return;
    }

    stopTimer();

    auto completed = std::move(viewed.compilation);

    const ScriptCompileResult& result = completed->result;

    if (viewed.page == nullptr || viewed.ruleId != completed->ruleId || viewed.page->getDocument().getAllContent() != completed->source) {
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

    showCompileStatus(result);
}

void TraversalRulesWindow::showCompileStatus(const ScriptCompileResult& result)
{
    const RuleProperties properties(traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, viewed.ruleId));

    const bool isLiveRule = traversalRuleState.activeRuleId == viewed.ruleId;

    const auto isError = [] (const ScriptDiagnostic& diagnostic) { return diagnostic.severity == ScriptDiagnostic::Severity::Error; };

    const int bytecodeTotal = static_cast<int>(result.bytecode.size());
    const int errorTotal    = static_cast<int>(std::ranges::count_if(result.diagnostics, isError));

    const juce::String bytecodeSize = juce::String(bytecodeTotal);
    const juce::String errorCount   = juce::String(errorTotal);

    bottomPanel.showCompileResult(viewed.ruleId, properties.ruleName, result.diagnostics);

    if (errorTotal == 1) {
        bottomPanel.showStatus("1 error", ArsNovaUI::BottomDrawer::StatusTone::Error);

        return;
    }

    if (errorTotal > 1) {
        bottomPanel.showStatus(errorCount + " errors", ArsNovaUI::BottomDrawer::StatusTone::Error);

        return;
    }

    if (! isLiveRule) {
        bottomPanel.showStatus("compiled to " + bytecodeSize + " bytes - press play to make this the live rule", ArsNovaUI::BottomDrawer::StatusTone::Success);

        return;
    }

    bottomPanel.showStatus("compiled to " + bytecodeSize + " bytes - live", ArsNovaUI::BottomDrawer::StatusTone::Success);
}

void TraversalRulesWindow::showCaretPosition()
{
    juce::StringArray segments = traversalRuleState.pathOf(viewed.ruleId);

    juce::String caretText;

    int entry = -1;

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

    if (entry >= 0) {
        segments.add(juce::String(viewed.outline.entries[static_cast<size_t>(entry)].name));
    }

    pathBar.segments             = segments;
    bottomPanel.drawer.caretText = caretText;

    pathBar.repaint();
    bottomPanel.drawer.repaint();
}

void TraversalRulesWindow::setPanelWidth(int newWidth)
{
    const int clamped = clampPanelWidth(newWidth);

    if (clamped == panelWidth) {
        return;
    }

    panelWidth = clamped;

    resized();
}

void TraversalRulesWindow::goToLocation(ErrorLogPane::Location location)
{
    const int lineIndex   = location.line - 1;
    const int columnIndex = location.column - 1;

    if (location.ruleId != viewed.ruleId) {
        openRule(location.ruleId);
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
    const int ruleId = tree.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::String source = tree.getProperty(ValueTreeIdentifiers::RuleSource).toString();

    const auto match = filePages.find(ruleId);

    if (property != ValueTreeIdentifiers::RuleSource) {
        triggerAsyncUpdate();

        return;
    }

    if (match != filePages.end() && match->second->getDocument().getAllContent() != source) {
        const juce::ScopedValueSetter<bool> silence(match->second->suppressTextChanged, true);

        match->second->loadContent(source);
    }

    if (ruleId == viewed.ruleId) {
        viewed.compilation.reset();

        startTimer(compileDelayMs);
    }
}

int TraversalRulesWindow::clampPanelWidth(int newWidth) const
{
    const int resizerWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * resizerWidthRatio);
    const int available    = getWidth() - minContentWidth;
    const int maxWidth     = juce::jmax(resizerWidth, available);

    return juce::jlimit(resizerWidth, maxWidth, newWidth);
}

int TraversalRulesWindow::outlineEntryAt(int line) const
{
    int found = -1;

    for (int index = 0; index < static_cast<int>(viewed.outline.entries.size()); ++index) {
        if (viewed.outline.entries[static_cast<size_t>(index)].line <= line) {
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

        if (state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, ruleId).isValid()) {
            ++page;

            continue;
        }

        if (viewed.page == page->second.get()) {
            removeChildComponent(viewed.page);

            viewed            = {};
            viewedRuleRemoved = true;
        }

        std::erase_if(tabBar.tabStrip.tabs, [ruleId](const ArsNovaUI::TabBar::Tab& tab) { return tab.id == ruleId; });

        page = filePages.erase(page);
    }
    return viewedRuleRemoved;
}
