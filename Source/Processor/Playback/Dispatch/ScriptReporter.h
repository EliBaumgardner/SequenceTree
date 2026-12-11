#pragma once

#include "Core/Traversal/ScriptRun.h"
#include "Processor/Channels/AudioUIBridge.h"

/*
    What a running script reaches when only its reports should leave it: what it prints goes to the
    rules window's Console and a fault that stops it goes to the Errors pane, each tagged with the
    walk that ran it, while moving the walk, asking a node's duration and playing a note answer as
    they do when the script has no host at all, so the script still sounds exactly as it did.

    TraversalStepper is one and moves the walk as well. It also keeps a second one, tagged like
    itself, that TraversalSession gives every walk it starts for the scripts the walk runs on its
    own - its advance, its modulator's choice and the setup of its variables - so their prints and faults
    reach the window too. It runs on the audio thread and only pushes to the bridge's lock-free
    queues.
*/

class ScriptReporter : public ScriptHost
{
public:

    explicit ScriptReporter(AudioUIBridge& audioBridge);

    int advance     (int steps)  noexcept [[clang::nonblocking]] override;
    int noteDuration(int nodeId) noexcept [[clang::nonblocking]] override;

    void playNote   (const ScriptNote& note)          noexcept [[clang::nonblocking]] override;
    void logConsole (const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]] override;
    void reportFault(const ScriptFault& fault)        noexcept [[clang::nonblocking]] override;

    AudioUIBridge& bridge;

    int runId       = -1;
    int traversalId = -1;
};
