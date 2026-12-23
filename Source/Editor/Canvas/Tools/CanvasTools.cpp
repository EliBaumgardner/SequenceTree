module SequenceTree.Editor;

CanvasTools::CanvasTools(KitUI::EditCanvas& canvas)
    : canvas(canvas)
{
}

void CanvasTools::select(CanvasTool tool)
{
    CanvasToolHandler* const previousHandler = activeHandler;

    active        = tool;
    activeHandler = handlers[tool];
    mouseTargets  = {};

    if (activeHandler != nullptr) {
        mouseTargets = activeHandler->mouseTargets;
    }

    for (const auto& [nodeId, node] : canvas.nodeManager.all()) {
        if (node != nullptr) {
            node->setInterceptsMouseClicks(mouseTargets.nodes, mouseTargets.nodeParts);
        }
    }

    if (previousHandler != nullptr) {
        previousHandler->switchTool(canvas, CanvasToolHandler::ToolSwitch::Left);
    }

    if (activeHandler != nullptr) {
        activeHandler->switchTool(canvas, CanvasToolHandler::ToolSwitch::Selected);
    }

    if (onToolChanged != nullptr) {
        onToolChanged(tool);
    }

    canvas.repaint();
}

void CanvasTools::toggle(CanvasTool tool)
{
    CanvasTool selected = tool;

    if (active == tool) {
        selected = CanvasTool::None;
    }

    select(selected);
}
