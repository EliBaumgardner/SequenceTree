#pragma once

#include "Core/Model/TraversalInfo.h"

/*
    The messages the editor sends to the audio thread, as plain structs: start a note preview from
    a node with one traversal's settings and a visit count, stop it, or turn its repeat on or off.
    They travel through a lock-free queue that playback empties once per audio block, so the editor
    never waits on the audio thread.

    NotePreviewGestures sends them and TraversalSession acts on them. BridgeCommands holds the
    messages that go the other way.
*/

namespace EditorCommands
{

struct Preview {

    enum class Kind { Start, Stop, SetRepeat };

    Kind kind = Kind::Stop;

    int nodeId     = -1;
    int visitCount = 1;

    TraversalInfo::Settings traversal;

    bool repeat = false;
};

}
