module SequenceTree.Editor;

FigureDocument::FigureDocument(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager)
    : KitUI::CanvasDocument({}, undoManager),
      ornamentLibraries    (ornamentLibraries)
{
}

juce::ValueTree FigureDocument::findNode(int nodeId) const
{
    return JuceKit::CanvasTree::withId(nodes, nodeId);
}

juce::ValueTree FigureDocument::addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys&)
{
    return OrnamentFigure::addNode(ornament, parentNodeId, position, JuceKit::Edit::join(undoManager));
}

int FigureDocument::growFrom(int nodeId) const
{
    const juce::ValueTree nodeTree = findNode(nodeId);

    if (! nodeTree.isValid() || JuceKit::CanvasTree::arrowsOf(nodeTree).getNumChildren() > 0) {
        return -1;
    }

    return nodeId;
}

void FigureDocument::addRootNode(juce::Point<int> position)
{
    OrnamentFigure::addNode(ornament, std::nullopt, position, JuceKit::Edit::join(undoManager));
}

void FigureDocument::moveNode(juce::ValueTree nodeTree, juce::Point<int> position)
{
    OrnamentFigure::setNodePosition(ornament, JuceKit::CanvasTree::idOf(nodeTree), position, JuceKit::Edit::join(undoManager));
}

void FigureDocument::removeNode(int nodeId)
{
    OrnamentFigure::removeNode(ornament, nodeId, JuceKit::Edit::join(undoManager));
}

void FigureDocument::addDanglingArrow(juce::ValueTree nodeTree, juce::Point<int> tipOffset)
{
    OrnamentFigure::addDanglingArrow(ornament, JuceKit::CanvasTree::idOf(nodeTree), tipOffset, JuceKit::Edit::join(undoManager));
}

void FigureDocument::setDanglingArrowTip(juce::ValueTree, juce::Point<int> tipOffset)
{
    OrnamentFigure::setLastNodeLength(ornament, tipOffset, JuceKit::Edit::join(undoManager));
}

void FigureDocument::removeDanglingArrow(juce::ValueTree)
{
    OrnamentFigure::removeDanglingArrow(ornament, JuceKit::Edit::join(undoManager));
}

void FigureDocument::connect(int, int, ConnectionGesture)
{
}

void FigureDocument::disconnect(int, int)
{
}

bool FigureDocument::canConnect(const KitUI::CanvasNode&, const KitUI::CanvasNode&) const
{
    return false;
}
