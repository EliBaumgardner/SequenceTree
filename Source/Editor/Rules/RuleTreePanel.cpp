module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import std;

RuleTreePanel::RuleTreePanel(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager)
    : treeView(traversalRuleState, undoManager)
{
    configureHeaderControls();

    viewport.setViewedComponent(&treeView, false);
    viewport.setScrollBarsShown(true, false);

    addAndMakeVisible(addButton);
    addAndMakeVisible(moreButton);
    addAndMakeVisible(filterEditor);
    addAndMakeVisible(viewport);
}

void RuleTreePanel::paint(juce::Graphics& graphics)
{
    const int separatorX       = KitUI::RowList::rowInset / 2;
    const int separatorWidth   = getWidth() - KitUI::RowList::rowInset;
    const int filterSeparatorY = filterEditor.getY() - separatorHeight;

    graphics.setColour(KitUI::CustomLookAndFeel::get(*this).borderColour);
    graphics.fillRect(separatorX, filterSeparatorY, separatorWidth, separatorHeight);
}

void RuleTreePanel::resized()
{
    auto bounds    = getLocalBounds();
    auto header    = bounds.removeFromTop(KitUI::Theme::barHeight).reduced(headerInset);
    auto filterRow = bounds.removeFromBottom(KitUI::RowList::rowHeight);

    const int buttonSize   = header.getHeight();
    const int filterIndent = KitUI::RowList::rowInset + KitUI::RowList::leadingWidth;

    moreButton.setBounds(header.removeFromRight(buttonSize));

    header.removeFromRight(KitUI::Theme::buttonGap);

    addButton.setBounds(header.removeFromRight(buttonSize));

    bounds.removeFromBottom(separatorHeight);

    filterEditor.setBounds(filterRow.withTrimmedLeft(filterIndent).withTrimmedRight(KitUI::RowList::rowInset));
    viewport    .setBounds(bounds);

    treeView.minimumHeight = viewport.getMaximumVisibleHeight();

    const int treeHeight = juce::jmax(treeView.minimumHeight, treeView.getHeight());

    treeView.setSize(viewport.getMaximumVisibleWidth(), treeHeight);

    treeView.rebuild();
}

void RuleTreePanel::lookAndFeelChanged()
{
    const KitUI::Theme& theme = KitUI::CustomLookAndFeel::get(*this);

    filterEditor.setColour(juce::TextEditor::textColourId, theme.softTextColour);
    filterEditor.applyColourToAllText(theme.softTextColour);
    filterEditor.applyFontToAllText(theme.font(KitUI::Theme::FontStyle::Regular, KitUI::RowList::rowFontHeight));
    filterEditor.setTextToShowWhenEmpty("Filter", theme.mutedTextColour);
}

void RuleTreePanel::configureHeaderControls()
{
    addButton .icon = &KitUI::IconLibrary::get().add;
    moreButton.icon = &KitUI::IconLibrary::get().more;

    addButton .onClick = [this] { treeView.onRuleAdded(treeView.folderForNewItem()); };
    moreButton.onClick = [this] { showMoreMenu(); };

    addButton .setTooltip("New rule");
    moreButton.setTooltip("More actions");

    filterEditor.onTextChange = [this] {
        treeView.filterText = filterEditor.getText().trim();

        treeView.rebuild();
    };

    filterEditor.setColour(juce::TextEditor::backgroundColourId,     juce::Colours::transparentBlack);
    filterEditor.setColour(juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
    filterEditor.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);

    filterEditor.setJustification(juce::Justification::centredLeft);
    filterEditor.setIndents(0, 0);
    filterEditor.setEscapeAndReturnKeysConsumed(false);
}

void RuleTreePanel::showMoreMenu()
{
    KitUI::ContextMenu menu;

    menu.addItem("new rule", KitUI::ContextMenu::ItemKind::Action, [this] { treeView.onRuleAdded(treeView.folderForNewItem()); });
    menu.addItem("new folder", KitUI::ContextMenu::ItemKind::Action, [this] { treeView.addFolder(treeView.folderForNewItem()); });

    menu.addSeparator();

    menu.addItem("expand all folders", KitUI::ContextMenu::ItemKind::Action, [this] { treeView.showFolders(RuleTreeView::FolderDisplay::Expanded); });
    menu.addItem("collapse all folders", KitUI::ContextMenu::ItemKind::Action, [this] { treeView.showFolders(RuleTreeView::FolderDisplay::Collapsed); });

    menu.show(moreButton);
}
