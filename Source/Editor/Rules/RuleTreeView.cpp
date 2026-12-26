module SequenceTree.Editor;

RuleTreeView::RuleTreeView(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager)
    : traversalRuleState(traversalRuleState),
      undoManager       (undoManager),
      renameEditor      (undoManager),
      reorderGestures   (traversalRuleState, undoManager)
{
    configureRenameEditor();

    addChildComponent(renameEditor);
}

void RuleTreeView::paintOverChildren(juce::Graphics& graphics)
{
    const KitUI::Theme& theme = KitUI::CustomLookAndFeel::get(*this);

    const RuleReorderGestures::DropPlacement placement = reorderGestures.drag.placement;

    const std::optional<int> dropItem = reorderGestures.drag.dropItem;

    std::optional<int> lineY;

    int lineX = rowInset;

    switch (placement) {
        case RuleReorderGestures::DropPlacement::Before: lineY = *dropItem * rowHeight;
            break;
        case RuleReorderGestures::DropPlacement::After:  lineY = (*dropItem + 1) * rowHeight;
            break;
        case RuleReorderGestures::DropPlacement::End:    lineY = static_cast<int>(items.size()) * rowHeight;
            break;
        case RuleReorderGestures::DropPlacement::Inside:
        case RuleReorderGestures::DropPlacement::None:
            break;
    }

    if (placement == RuleReorderGestures::DropPlacement::Before || placement == RuleReorderGestures::DropPlacement::After) {
        lineX = rowInset + items[static_cast<std::size_t>(*dropItem)].depth * indentWidth;
    }

    if (lineY.has_value()) {
        const int dropLineTop   = *lineY - dropLineHeight / 2;
        const int dropLineWidth = getWidth() - lineX - rowInset;

        graphics.setColour(theme.accentColour);
        graphics.fillRect(lineX, dropLineTop, dropLineWidth, dropLineHeight);
    }
}

void RuleTreeView::resized()
{
    for (int index = 0; index < static_cast<int>(items.size()); ++index) {
        const RuleTreeItem& item = items[static_cast<std::size_t>(index)];

        const int left = rowInset + item.depth * indentWidth + leadingWidth;

        if (renaming == ItemRef { item.kind, item.id }) {
            const int renameTop   = index * rowHeight;
            const int renameWidth = juce::jmax(0, getWidth() - left - rowInset);

            renameEditor.setBounds(left, renameTop, renameWidth, rowHeight);

            return;
        }
    }

    if (renaming.has_value()) {
        renaming.reset();

        renameEditor.setVisible(false);
    }
}

void RuleTreeView::mouseDown(const juce::MouseEvent& event)
{
    renameEditor.commitValue();

    const std::optional<int> index = rowIndexAt(event.y);

    reorderGestures.press(index);

    if (event.mods.isPopupMenu()) {
        showRowMenu(index);

        return;
    }

    if (! index.has_value()) {
        return;
    }

    selected = ItemRef { items[static_cast<std::size_t>(*index)].kind, items[static_cast<std::size_t>(*index)].id };

    styleRows();

    repaint();
}

void RuleTreeView::mouseDrag(const juce::MouseEvent& event)
{
    juce::Viewport* viewport = findParentComponentOfClass<juce::Viewport>();

    const std::optional<int> index = rowIndexAt(event.y);

    float fraction = 0.0f;

    if (! reorderGestures.drag.pressedItem.has_value() || filterText.isNotEmpty() || event.mods.isPopupMenu()) {
        return;
    }

    if (! reorderGestures.drag.active && event.getDistanceFromDragStart() < RuleReorderGestures::dragThreshold) {
        return;
    }

    if (index.has_value()) {
        const int rowOffset = event.y - *index * rowHeight;

        fraction = static_cast<float>(rowOffset) / static_cast<float>(rowHeight);
    }

    hoveredRow.reset();

    reorderGestures.updateDrop(items, index, fraction);

    styleRows();

    if (viewport != nullptr) {
        const juce::Point<int> position = event.getEventRelativeTo(viewport).getPosition();

        viewport->autoScroll(position.x, position.y, autoScrollEdge, autoScrollSpeed);
    }

    repaint();
}

void RuleTreeView::mouseUp(const juce::MouseEvent& event)
{
    const std::optional<int> index   = rowIndexAt(event.y);
    const std::optional<int> pressed = reorderGestures.drag.pressedItem;

    RuleTreeItem item;

    if (finishReorder()) {
        return;
    }

    reorderGestures.press(std::nullopt);

    if (! pressed.has_value() || index != pressed || event.mods.isPopupMenu() || event.getNumberOfClicks() > 1) {
        return;
    }

    item = items[static_cast<std::size_t>(*index)];

    if (item.kind == RuleItemKind::Rule) {
        onRuleOpened(item.id);

        return;
    }

    if (filterText.isNotEmpty()) {
        return;
    }

    if (collapsedFolders.erase(item.id) == 0) {
        collapsedFolders.insert(item.id);
    }

    rebuild();
}

void RuleTreeView::mouseDoubleClick(const juce::MouseEvent& event)
{
    const std::optional<int> index = rowIndexAt(event.y);

    RuleTreeItem item;

    if (! index.has_value() || event.mods.isPopupMenu()) {
        return;
    }

    item = items[static_cast<std::size_t>(*index)];

    if (item.kind == RuleItemKind::Folder) {
        collapsedFolders.erase(item.id);
    }

    beginRename(item.kind, item.id);
}

void RuleTreeView::rebuild()
{
    rows.clear();
    items.clear();

    addItems(0, 0);

    reorderGestures.press(std::nullopt);

    styleRows();

    layoutRows();

    resized();
}

void RuleTreeView::revealRule(int ruleId)
{
    juce::Viewport* viewport = findParentComponentOfClass<juce::Viewport>();

    int folderId = traversalRuleState.folderOfRule(ruleId);

    for (int step = 0; step <= traversalRuleState.folders.getNumChildren() && folderId > 0; ++step) {
        collapsedFolders.erase(folderId);

        folderId = traversalRuleState.parentOfFolder(folderId);
    }

    selected = ItemRef { RuleItemKind::Rule, ruleId };

    rebuild();

    for (int index = 0; viewport != nullptr && index < static_cast<int>(items.size()); ++index) {
        const int top    = index * rowHeight;
        const int viewY  = viewport->getViewPositionY();
        const int height = viewport->getMaximumVisibleHeight();

        if (items[static_cast<std::size_t>(index)].kind != RuleItemKind::Rule || items[static_cast<std::size_t>(index)].id != ruleId) {
            continue;
        }

        if (top < viewY) {
            viewport->setViewPosition(0, top);
        }
        else if (top + rowHeight > viewY + height) {
            const int alignedViewY = top + rowHeight - height;

            viewport->setViewPosition(0, alignedViewY);
        }

        return;
    }
}

void RuleTreeView::beginRename(RuleItemKind kind, int id)
{
    juce::ValueTree tree = traversalRuleState.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, id);

    juce::Identifier property = ValueTreeIdentifiers::FolderName;

    if (kind == RuleItemKind::Rule) {
        tree     = traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, id);
        property = ValueTreeIdentifiers::RuleName;
    }

    renameEditor.commitValue();

    renaming = ItemRef { kind, id };

    rebuild();

    if (! renaming.has_value()) {
        return;
    }

    renameEditor.bindEditor(tree, property);
    renameEditor.setVisible(true);
    renameEditor.beginEditing();
}

void RuleTreeView::addFolder(int parentFolderId)
{
    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    const juce::ValueTree folder = traversalRuleState.addFolder(parentFolderId, edit);

    const FolderProperties properties(folder);

    collapsedFolders.erase(parentFolderId);

    selected = ItemRef { RuleItemKind::Folder, properties.folderId };

    beginRename(RuleItemKind::Folder, properties.folderId);
}

void RuleTreeView::showFolders(FolderDisplay display)
{
    const juce::ValueTree& folders = traversalRuleState.folders;

    collapsedFolders.clear();

    for (int i = 0; display == FolderDisplay::Collapsed && i < folders.getNumChildren(); ++i) {
        const FolderProperties folder(folders.getChild(i));

        const int folderId = folder.folderId;

        collapsedFolders.insert(folderId);
    }

    rebuild();
}

int RuleTreeView::folderForNewItem() const
{
    bool folderExists = false;

    if (! selected.has_value()) {
        return 0;
    }

    folderExists = traversalRuleState.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, selected->id).isValid();

    if (selected->kind == RuleItemKind::Folder && folderExists) {
        return selected->id;
    }

    if (selected->kind == RuleItemKind::Rule) {
        return traversalRuleState.folderOfRule(selected->id);
    }

    return 0;
}

void RuleTreeView::configureRenameEditor()
{
    auto nameFormat = std::make_unique<KitUI::TextFormat>(KitUI::TextFormat::labelTextLength, KitUI::TextFormat::labelCharacters);

    nameFormat->rejectsEmptyText = true;
    renameEditor.fontStyle       = KitUI::Theme::FontStyle::Regular;
    renameEditor.fontHeight      = rowFontHeight;
    renameEditor.setFormat(std::move(nameFormat));
    renameEditor.setJustification(juce::Justification::centredLeft);

    renameEditor.onEditFinished = [this] {
        renaming.reset();

        renameEditor.setVisible(false);

        rebuild();
    };

    renameEditor.textEditor->onEscapeKey = [this] {
        renameEditor.textEditor->setText(renameEditor.boundValue.toString(), false);

        renameEditor.commitValue();
    };
}

void RuleTreeView::addItems(int parentId, int depth)
{
    const juce::ValueTree& folders = traversalRuleState.folders;
    const juce::ValueTree& rules   = traversalRuleState.rules;

    const bool filtering = filterText.isNotEmpty();

    if (depth > folders.getNumChildren()) {
        return;
    }

    addFolderItems(folders, parentId, filtering, depth);
    addRuleItems  (rules,   parentId, filtering, depth);
}

void RuleTreeView::styleRows()
{
    for (int index = 0; index < static_cast<int>(items.size()); ++index) {
        const RuleTreeItem& item = items[static_cast<std::size_t>(index)];

        Row& row = rows[static_cast<std::size_t>(index)];

        const bool isSelected   = selected == ItemRef { item.kind, item.id };
        const bool isDropTarget = reorderGestures.drag.placement == RuleReorderGestures::DropPlacement::Inside && index == reorderGestures.drag.dropItem;
        const bool isRenaming   = renaming == ItemRef { item.kind, item.id };
        const bool isViewed     = item.kind == RuleItemKind::Rule && item.id == viewedRuleId;

        row.style    = RowStyle::Item;
        row.fill     = RowFill::None;
        row.outlined = isDropTarget || isRenaming;

        if (isDropTarget) {
            row.fill = RowFill::Accent;
        }
        else if (isRenaming || isSelected) {
            row.fill = RowFill::Selected;
        }

        if (isSelected || isDropTarget || isViewed) {
            row.style = RowStyle::Emphasised;
        }
    }
}

void RuleTreeView::showRowMenu(std::optional<int> itemIndex)
{
    KitUI::ContextMenu menu;

    RuleTreeItem item;

    int targetFolder = 0;

    if (itemIndex.has_value()) {
        item         = items[static_cast<std::size_t>(*itemIndex)];
        targetFolder = item.parentId;
    }

    if (itemIndex.has_value() && item.kind == RuleItemKind::Folder) {
        targetFolder = item.id;
    }

    if (itemIndex.has_value() && item.kind == RuleItemKind::Rule) {
        menu.addItem("open",      KitUI::ContextMenu::ItemKind::Action, [this, item] { onRuleOpened(item.id); });
        menu.addItem("make live", KitUI::ContextMenu::ItemKind::Action, [this, item] { onRuleMadeLive(item.id); }, item.id != liveRuleId);
        menu.addSeparator();
    }

    menu.addItem("new rule",   KitUI::ContextMenu::ItemKind::Action, [this, targetFolder] { onRuleAdded(targetFolder); });
    menu.addItem("new folder", KitUI::ContextMenu::ItemKind::Action, [this, targetFolder] { addFolder(targetFolder); });

    if (itemIndex.has_value()) {
        menu.addSeparator();
        menu.addItem("rename",    KitUI::ContextMenu::ItemKind::Action, [this, item] { beginRename(item.kind, item.id); });
        menu.addItem("delete...", KitUI::ContextMenu::ItemKind::Action, [this, item] { confirmRemoval(item); });
    }

    menu.show(*this);
}

void RuleTreeView::confirmRemoval(const RuleTreeItem& item)
{
    const juce::Component::SafePointer<RuleTreeView> safeThis(this);

    const RuleItemKind kind = item.kind;

    const int id = item.id;

    int ruleCount = 0;

    const bool holdsLiveRule = kind == RuleItemKind::Folder && traversalRuleState.isInsideFolder(traversalRuleState.folderOfRule(traversalRuleState.activeRuleId), id);

    const RuleProperties   rule  (traversalRuleState.rules.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, id));
    const FolderProperties folder(traversalRuleState.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, id));

    juce::String name = rule.ruleName;
    juce::String noun = "rules";
    juce::String message;

    if (kind == RuleItemKind::Folder) {
        name      = folder.folderName;
        ruleCount = traversalRuleState.countRulesInside(id);
    }

    if (holdsLiveRule) {
        --ruleCount;
    }

    if (kind == RuleItemKind::Folder && ruleCount == 0 && ! holdsLiveRule) {
        onFolderRemoved(id);

        return;
    }

    if (ruleCount == 1) {
        noun = "rule";
    }

    message = "Delete the rule \"" + name + "\"?";

    if (kind == RuleItemKind::Folder) {
        message = "Delete the folder \"" + name + "\" and the " + juce::String(ruleCount) + " " + noun + " in it?";
    }

    if (holdsLiveRule) {
        message += " The live rule moves out of the folder instead of being deleted.";
    }

    const KitUI::Dialog::Button deleteButton { "Delete", [safeThis, kind, id]() {
        if (safeThis == nullptr) {
            return;
        }

        if (kind == RuleItemKind::Rule) {
            safeThis->onRuleRemoved(id);
        }
        else {
            safeThis->onFolderRemoved(id);
        }
    } };

    KitUI::Dialog::confirm(*this, "Delete", message, deleteButton);
}

void RuleTreeView::addRuleItems(const juce::ValueTree& rules, int parentId, const bool filtering, int depth)
{
    for (int i = 0; i < rules.getNumChildren(); ++i) {
        const juce::ValueTree rule = rules.getChild(i);

        const RuleProperties properties(rule);

        const int id = RuleProperties(rule).id;

        RuleTreeItem item;

        Row row;

        if (traversalRuleState.folderOfRule(id) != parentId || (filtering && ! properties.ruleName.get().containsIgnoreCase(filterText))) {
            continue;
        }

        item.id       = id;
        item.parentId = parentId;
        item.depth    = depth;
        row.depth     = depth;
        row.marked    = id == liveRuleId;

        if (renaming != ItemRef { RuleItemKind::Rule, id }) {
            row.text = properties.ruleName;
        }

        items.push_back(item);
        rows.push_back(row);
    }
}

void RuleTreeView::addFolderItems(const juce::ValueTree& folders, int parentId, const bool filtering, int depth)
{
    for (int i = 0; i < folders.getNumChildren(); ++i) {
        const FolderProperties folder(folders.getChild(i));

        const int id = folder.folderId;

        RuleTreeItem item;

        Row row;

        if (traversalRuleState.parentOfFolder(id) != parentId || (filtering && ! folderHasMatch(id))) {
            continue;
        }

        item.kind     = RuleItemKind::Folder;
        item.id       = id;
        item.parentId = parentId;
        item.depth    = depth;
        item.expanded = filtering || collapsedFolders.count(id) == 0;
        row.depth     = depth;
        row.icon      = &KitUI::IconLibrary::get().chevronRight;

        if (item.expanded) {
            row.icon = &KitUI::IconLibrary::get().chevronDown;
        }

        if (renaming != ItemRef { RuleItemKind::Folder, id }) {
            row.text = folder.folderName;
        }

        items.push_back(item);
        rows.push_back(row);

        if (item.expanded) {
            const int childDepth = depth + 1;

            addItems(id, childDepth);
        }
    }
}

bool RuleTreeView::folderHasMatch(int folderId) const
{
    const juce::ValueTree& rules = traversalRuleState.rules;

    for (int i = 0; i < rules.getNumChildren(); ++i) {
        const juce::ValueTree rule = rules.getChild(i);

        const int ruleId = RuleProperties(rule).id;

        const RuleProperties properties(rule);

        const juce::String name = properties.ruleName;

        if (name.containsIgnoreCase(filterText)
            && traversalRuleState.isInsideFolder(traversalRuleState.folderOfRule(ruleId), folderId)) {
            return true;
        }
    }

    return false;
}

bool RuleTreeView::finishReorder()
{
    if (reorderGestures.drag.active) {
        if (reorderGestures.drag.placement == RuleReorderGestures::DropPlacement::Inside) {
            collapsedFolders.erase(items[static_cast<std::size_t>(*reorderGestures.drag.dropItem)].id);
        }

        reorderGestures.moveDraggedItem(items);

        styleRows();

        repaint();

        return true;
    }

    return false;
}
