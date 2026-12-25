module SequenceTree.Editor;

EditorCommandManager::EditorCommandManager(SequenceTreeAudioProcessor& processor, EditorWorkspace& workspace)
    : processor(processor),
      workspace(workspace)
{
    registerAllCommandsForTarget(this);
}

void EditorCommandManager::getAllCommands(juce::Array<juce::CommandID>& commands)
{
    const juce::Array<juce::CommandID> editorCommands { toggleNotePreviewCommand,
        juce::StandardApplicationCommandIDs::del,   juce::StandardApplicationCommandIDs::undo,
        juce::StandardApplicationCommandIDs::redo,  juce::StandardApplicationCommandIDs::copy,
        juce::StandardApplicationCommandIDs::paste, juce::StandardApplicationCommandIDs::selectAll };

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone) {
        commands.add(togglePlaybackCommand);
    }

    commands.addArray(editorCommands);
}

void EditorCommandManager::getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info)
{
    const juce::ModifierKeys noModifiers;
    const juce::ModifierKeys command      = juce::ModifierKeys::commandModifier;
    const juce::ModifierKeys commandShift = juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier;

    switch (commandID) {
        case togglePlaybackCommand: {
            info.setInfo("Play / Pause", "Start or pause playback", "Transport", 0);
            info.addDefaultKeypress(juce::KeyPress::spaceKey, noModifiers);

            break;
        }
        case toggleNotePreviewCommand: {
            info.setInfo("Note Preview Tool", "Turn the note preview tool on or off", "Tools", 0);
            info.addDefaultKeypress('q', noModifiers);

            break;
        }
        case juce::StandardApplicationCommandIDs::del: {
            info.setInfo("Delete", "Delete the selected nodes", "Editing", 0);
            info.addDefaultKeypress(juce::KeyPress::deleteKey, noModifiers);
            info.addDefaultKeypress(juce::KeyPress::backspaceKey, noModifiers);

            break;
        }
        case juce::StandardApplicationCommandIDs::undo: {
            info.setInfo("Undo", "Undo the last graph edit", "Editing", 0);
            info.addDefaultKeypress('z', command);

            break;
        }
        case juce::StandardApplicationCommandIDs::redo: {
            info.setInfo("Redo", "Redo the last undone graph edit", "Editing", 0);
            info.addDefaultKeypress('z', commandShift);
            info.addDefaultKeypress('y', command);

            break;
        }
        case juce::StandardApplicationCommandIDs::copy: {
            info.setInfo("Copy", "Copy the selected nodes", "Editing", 0);
            info.addDefaultKeypress('c', command);

            break;
        }
        case juce::StandardApplicationCommandIDs::paste: {
            info.setInfo("Paste", "Paste the copied nodes", "Editing", 0);
            info.addDefaultKeypress('v', command);

            break;
        }
        case juce::StandardApplicationCommandIDs::selectAll: {
            info.setInfo("Select All", "Select every node on the canvas", "Editing", 0);
            info.addDefaultKeypress('a', command);

            break;
        }
        default: {
            break;
        }
    }
}

bool EditorCommandManager::perform(const InvocationInfo& info)
{
    juce::UndoManager& undoManager = processor.document.undoManager;

    switch (info.commandID) {
        case togglePlaybackCommand: {
            if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone) {
                return false;
            }

            const bool shouldPlay = !processor.playback.standalonePlayRequested.load();

            processor.playback.standalonePlayRequested.store(shouldPlay);

            workspace.applyPlaybackState(shouldPlay);

            return true;
        }
        case toggleNotePreviewCommand: {
            workspace.nodeCanvas.tools.toggle(CanvasTool::NotePreview);

            return true;
        }
        case juce::StandardApplicationCommandIDs::undo: {
            undoManager.undo();

            return true;
        }
        case juce::StandardApplicationCommandIDs::redo: {
            undoManager.redo();

            return true;
        }
        default: {
            return performGraphEdit(info.commandID);
        }
    }
}

juce::ApplicationCommandTarget* EditorCommandManager::getFirstCommandTarget(juce::CommandID commandID)
{
    juce::Component* const                focusedComponent = juce::Component::getCurrentlyFocusedComponent();
    juce::ApplicationCommandTarget* const focusedTarget    = findTargetForComponent(focusedComponent);

    const bool focusedTargetHandlesCommand = focusedTarget != nullptr && focusedTarget->getTargetForCommand(commandID) != nullptr;

    if (focusedTargetHandlesCommand) {
        return focusedTarget;
    }

    const bool graphEdit = commandID == juce::StandardApplicationCommandIDs::del || commandID == juce::StandardApplicationCommandIDs::copy
                        || commandID == juce::StandardApplicationCommandIDs::paste || commandID == juce::StandardApplicationCommandIDs::selectAll;

    if (graphEdit && focusedComponent != nullptr && focusedComponent->getTopLevelComponent() != workspace.nodeCanvas.getTopLevelComponent()) {
        return nullptr;
    }

    return this;
}

juce::ApplicationCommandTarget* EditorCommandManager::getNextCommandTarget()
{
    return nullptr;
}

bool EditorCommandManager::performGraphEdit(juce::CommandID commandID)
{
    SelectionGestures& selectionGestures = workspace.nodeController.selectionGestures;

    switch (commandID) {
        case juce::StandardApplicationCommandIDs::del: {
            selectionGestures.deleteSelection();

            return true;
        }
        case juce::StandardApplicationCommandIDs::copy: {
            selectionGestures.copySelection();

            return true;
        }
        case juce::StandardApplicationCommandIDs::paste: {
            const juce::Point<int> pastePosition = pastePositionOnCanvas();

            selectionGestures.pasteAt(pastePosition);

            return true;
        }
        case juce::StandardApplicationCommandIDs::selectAll: {
            workspace.nodeCanvas.nodeManager.selectAll();

            return true;
        }
        default: {
            return false;
        }
    }
}

juce::Point<int> EditorCommandManager::pastePositionOnCanvas()
{
    NodeCanvas&         nodeCanvas = workspace.nodeCanvas;
    KitUI::DynamicPort& port       = workspace.port;

    const juce::Point<int> portCentre = port.getLocalBounds().getCentre();

    const bool mouseOverPort = port.getLocalBounds().contains(port.getMouseXYRelative());

    juce::Point<float> pastePoint = nodeCanvas.getLocalPoint(&port, portCentre).toFloat();

    if (mouseOverPort) {
        pastePoint = nodeCanvas.getMouseXYRelative().toFloat();
    }

    const juce::Point<int> pastePosition = pastePoint.transformedBy(nodeCanvas.modelTransform).roundToInt();
    return pastePosition;
}
