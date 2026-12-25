export module SequenceTree.Processor:EditorCommands;

import SequenceTree.Core;
import std;

/*
    EditorCommands describes how the editor asks playback to start, repeat or stop a preview. A
    start request includes the chosen node, voice settings and pass to hear. Playback can prepare
    the counters for that pass without making the user listen through the earlier ones.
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
