module SequenceTree.Editor;

RuleReorderGestures::RuleReorderGestures(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager)
    : traversalRuleState(traversalRuleState),
      undoManager       (undoManager)
{
}

void RuleReorderGestures::press(std::optional<int> itemIndex)
{
    current = {};

    current.pressedItem = itemIndex;
}

void RuleReorderGestures::updateDrop(std::span<const RuleTreeItem> items, std::optional<int> targetIndex, float fraction)
{
    const RuleTreeItem& dragged = items[static_cast<std::size_t>(*current.pressedItem)];

    int targetParent = 0;

    current.active    = true;
    current.dropItem  = targetIndex;
    current.placement = DropPlacement::End;

    if (targetIndex.has_value()) {
        const RuleTreeItem& target = items[static_cast<std::size_t>(*targetIndex)];

        targetParent      = target.parentId;
        current.placement = DropPlacement::After;

        if (fraction < halfway) {
            current.placement = DropPlacement::Before;
        }

        if (target.kind == RuleItemKind::Folder && fraction >= insideEdge && (target.expanded || fraction <= 1.0f - insideEdge)) {
            targetParent      = target.id;
            current.placement = DropPlacement::Inside;
        }
    }

    if (targetIndex == current.pressedItem || (dragged.kind == RuleItemKind::Folder && traversalRuleState.isInsideFolder(targetParent, dragged.id))) {
        current.placement = DropPlacement::None;
    }
}

void RuleReorderGestures::moveDraggedItem(std::span<const RuleTreeItem> items)
{
    RuleTreeItem dragged;

    const Drag finished = std::exchange(current, {});

    const DropPlacement dropPlacement = finished.placement;

    const int itemCount = static_cast<int>(items.size());

    int parentId = 0;

    std::optional<int> beforeId;

    if (dropPlacement == DropPlacement::None || ! finished.pressedItem.has_value() || *finished.pressedItem >= itemCount) {
        return;
    }

    dragged = items[static_cast<std::size_t>(*finished.pressedItem)];

    if (dropPlacement == DropPlacement::Inside) {
        parentId = items[static_cast<std::size_t>(*finished.dropItem)].id;
    }

    if (dropPlacement == DropPlacement::Before || dropPlacement == DropPlacement::After) {
        parentId = items[static_cast<std::size_t>(*finished.dropItem)].parentId;
        beforeId = followingItemId(items, dragged, finished);
    }

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    if (dragged.kind == RuleItemKind::Rule) {
        traversalRuleState.moveRule(dragged.id, parentId, beforeId, edit);
    }
    else {
        traversalRuleState.moveFolder(dragged.id, parentId, beforeId, edit);
    }
}

std::optional<int> RuleReorderGestures::followingItemId(std::span<const RuleTreeItem> items, const RuleTreeItem& dragged, const Drag& finished) const
{
    const RuleTreeItem& target = items[static_cast<std::size_t>(*finished.dropItem)];

    if (target.kind == dragged.kind && finished.placement == DropPlacement::Before) {
        return target.id;
    }

    if (target.kind == dragged.kind) {
        return nextSiblingId(items, *finished.dropItem);
    }

    if (dragged.kind != RuleItemKind::Rule) {
        return std::nullopt;
    }

    for (const RuleTreeItem& candidate : items) {
        if (candidate.kind == RuleItemKind::Rule && candidate.parentId == target.parentId && candidate.id != dragged.id) {
            return candidate.id;
        }
    }

    return std::nullopt;
}

std::optional<int> RuleReorderGestures::nextSiblingId(std::span<const RuleTreeItem> items, int itemIndex) const
{
    const RuleTreeItem& item = items[static_cast<std::size_t>(itemIndex)];

    for (int index = itemIndex + 1; index < static_cast<int>(items.size()); ++index) {
        const RuleTreeItem& candidate = items[static_cast<std::size_t>(index)];

        if (candidate.depth < item.depth) {
            return std::nullopt;
        }

        if (candidate.depth == item.depth && candidate.kind == item.kind && candidate.parentId == item.parentId) {
            return candidate.id;
        }
    }

    return std::nullopt;
}
