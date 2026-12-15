#include "NodeController.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Nodes/Node.h"
#include "Editor/Arrows/Arrow.h"
#include "Processor/Document/Graph/GraphState.h"

#include "Editor/Canvas/GraphDocument.h"

NodeController::NodeController(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, NotePreviewGestures& notePreviewGestures, OrnamentLibraries& ornamentLibraries, Clipboard& clipboard)
    : ArsNovaUI::CanvasController(nodeCanvas, graphDocument),
      selectionGestures          (graphDocument.graphState, graphDocument.undoManager, nodeCanvas, clipboard),
      encapsulationGestures      (nodeCanvas.nodeManager, nodeCanvas.encapsulationView, graphDocument.graphState, graphDocument.undoManager),
      durationArrowGestures      (nodeCanvas.hitTester, nodeCanvas.durationArrowView, graphDocument.undoManager),
      ornamentApplier            (ornamentLibraries, graphDocument.undoManager),
      arrowMenu                  (nodeCanvas, graphDocument.graphState, graphDocument.undoManager),
      notePreviewGestures        (notePreviewGestures),
      nodeCanvas                 (nodeCanvas)
{
    ornamentApplier.onDismiss = [this]() {
        this->nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);
    };

    nodeGestures.onChildCreated = [this](int parentNodeId, const juce::ValueTree& child) {
        encapsulationGestures.adoptCreatedChild(parentNodeId, child);
    };

    nodeCanvas.toolHandlers[std::to_underlying(NodeCanvas::CanvasTool::Paint)]       = &nodeCanvas.valueField;
    nodeCanvas.toolHandlers[std::to_underlying(NodeCanvas::CanvasTool::Span)]        = &encapsulationGestures;
    nodeCanvas.toolHandlers[std::to_underlying(NodeCanvas::CanvasTool::NotePreview)] = &notePreviewGestures;
    nodeCanvas.toolHandlers[std::to_underlying(NodeCanvas::CanvasTool::Ornament)]    = &ornamentApplier;
}

NodeController::~NodeController()
{
    if (nodeCanvas.activeToolHandler != nullptr) {
        nodeCanvas.activeToolHandler->switchTool(nodeCanvas, CanvasToolHandler::ToolSwitch::Left);
    }

    nodeCanvas.toolHandlers.fill(nullptr);

    nodeCanvas.activeToolHandler = nullptr;
}

void NodeController::mouseDown(const juce::MouseEvent& e)
{
    const juce::Point<float> clickPoint = e.getEventRelativeTo(&nodeCanvas).position.transformedBy(nodeCanvas.modelTransform);

    CanvasToolHandler* const toolHandler = nodeCanvas.activeToolHandler;

    gesture           = Gesture::Idle;
    graphGesture      = GraphGesture::None;
    draggingValueNode = nullptr;

    if (respondToOptionClick(e)) {
        return;
    }

    if (e.mods.isCtrlDown() && e.mods.isLeftButtonDown() && durationArrowGestures.beginDrag(clickPoint)) {
        graphGesture = GraphGesture::DurationDrag;

        return;
    }

    if (toolHandler != nullptr && toolHandler->respondToToolMouse(e, CanvasToolHandler::MouseAction::Down)) {
        return;
    }

    if (auto* const markView = dynamic_cast<OrnamentMarkView*>(e.eventComponent)) {
        ornamentApplier.respondToMarkClick(e, *markView);

        return;
    }

    if (dynamic_cast<NodeCanvas*>(e.eventComponent) != nullptr) {
        if (!e.mods.isShiftDown() && e.mods.isRightButtonDown()) {
            if (ArsNovaUI::CanvasArrow* clickedArrow = nodeCanvas.hitTester.arrowNear(clickPoint, ArsNovaUI::ArrowGestures::arrowHoverRadius)) {
                Arrow* const graphArrow = static_cast<Arrow*>(clickedArrow);

                arrowMenu.showArrowContextMenu(graphArrow);

                return;
            }

            selectionGestures.showSelectionMenu(clickPoint.roundToInt());

            return;
        }

        if (e.mods.isShiftDown() && e.mods.isLeftButtonDown() && arrowGestures.arrowMode) {
            graphGesture = GraphGesture::BoxSelecting;

            boxSelectionGestures.begin(clickPoint.roundToInt());

            return;
        }
    }

    if (Node* clickedNode = dynamic_cast<Node*>(e.eventComponent)) {
        const bool isValueScrub = clickedNode->nodeValueEditor.isVisible() && e.mods.isCtrlDown() && ! e.mods.isShiftDown();

        if (! isValueScrub && e.mods.isRightButtonDown() && ! e.mods.isShiftDown() && encapsulationGestures.toggleEncapsulationExpansion(*clickedNode)) {
            return;
        }
    }

    ArsNovaUI::CanvasController::mouseDown(e);
}

void NodeController::mouseUp(const juce::MouseEvent& e)
{
    CanvasToolHandler* const toolHandler = nodeCanvas.activeToolHandler;

    if (graphGesture == GraphGesture::BoxSelecting) {
        graphGesture = GraphGesture::None;

        boxSelectionGestures.finish();

        return;
    }

    if (graphGesture == GraphGesture::ToolToggle || graphGesture == GraphGesture::DurationDrag) {
        graphGesture = GraphGesture::None;

        return;
    }

    if (toolHandler != nullptr && toolHandler->respondToToolMouse(e, CanvasToolHandler::MouseAction::Up)) {
        return;
    }

    if (toolHandler != nullptr && ! toolHandler->keepsStandardEditing && gesture == Gesture::Idle) {
        draggingValueNode = nullptr;

        nodeGestures.finishDrag();

        return;
    }

    ArsNovaUI::CanvasController::mouseUp(e);
}

void NodeController::mouseEnter(const juce::MouseEvent& e)
{
    if (! nodeCanvas.mouseTargets.nodes) {
        return;
    }

    ArsNovaUI::CanvasController::mouseEnter(e);
}

void NodeController::mouseExit(const juce::MouseEvent& e)
{
    if (! nodeCanvas.mouseTargets.nodes) {
        return;
    }

    ArsNovaUI::CanvasController::mouseExit(e);
}

void NodeController::mouseMove(const juce::MouseEvent& e)
{
    const juce::Point<float> cursor = e.getEventRelativeTo(&nodeCanvas).position.transformedBy(nodeCanvas.modelTransform);

    if (! nodeCanvas.mouseTargets.nodes) {
        return;
    }

    nodeCanvas.fadeFlagArrows(cursor);

    durationArrowGestures.updateHover(cursor, e.mods.isCtrlDown());

    ArsNovaUI::CanvasController::mouseMove(e);
}

void NodeController::mouseDrag(const juce::MouseEvent& e)
{
    CanvasToolHandler* const toolHandler = nodeCanvas.activeToolHandler;

    const juce::Point<float> cursor = e.getEventRelativeTo(&nodeCanvas).position.transformedBy(nodeCanvas.modelTransform);

    if (graphGesture == GraphGesture::ToolToggle) {
        return;
    }

    if (graphGesture == GraphGesture::DurationDrag) {
        durationArrowGestures.dragTo(cursor);

        return;
    }

    if (toolHandler != nullptr && toolHandler->respondToToolMouse(e, CanvasToolHandler::MouseAction::Drag)) {
        return;
    }

    if (graphGesture == GraphGesture::BoxSelecting) {
        boxSelectionGestures.update(e);

        return;
    }

    ArsNovaUI::CanvasController::mouseDrag(e);
}

bool NodeController::respondToOptionClick(const juce::MouseEvent& e)
{
    if (e.mods.isAltDown() && e.mods.isLeftButtonDown()) {
        graphGesture = GraphGesture::ToolToggle;

        if (dynamic_cast<Node*>(e.eventComponent) == nullptr) {
            nodeCanvas.toggleTool(NodeCanvas::CanvasTool::NotePreview);

            return true;
        }

        if (nodeCanvas.activeTool != NodeCanvas::CanvasTool::NotePreview) {
            nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::NotePreview);
        }

        notePreviewGestures.respondToToolMouse(e, CanvasToolHandler::MouseAction::Down);

        return true;
    }

    return false;
}
