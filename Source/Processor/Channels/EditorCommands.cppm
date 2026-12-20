export module SequenceTree.Processor:EditorCommands;

import SequenceTree.Core;
import std;

/*
    EditorCommands::Preview describes a request to start or stop a note preview or change whether
    the preview repeats. NotePreviewGestures writes the request to
    TraversalSession::previewRequests on the message thread. TraversalSession reads the queue on
    the audio thread and applies the request to the preview traversal.
*/

export namespace EditorCommands
{

struct Preview {

    enum class Kind { Start, Stop, SetRepeat };

    Kind kind = Kind::Stop;

    std::optional<NodeInfo::Id> nodeId {};

    int visitCount = 1;

    TraversalInfo::Settings traversal;

    bool repeat = false;
};

}
