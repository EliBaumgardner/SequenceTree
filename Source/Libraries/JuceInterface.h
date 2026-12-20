#pragma once

import std;

export import "Libraries/JuceProcessor.h";

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Bars/BottomDrawer.h>
#include <ArsNovaUI/Bars/PathBar.h>
#include <ArsNovaUI/Bars/TabBar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Buttons/ToggleSwitch.h>
#include <ArsNovaUI/Buttons/ValueSlider.h>
#include <ArsNovaUI/Canvas/ArrowAnimation.h>
#include <ArsNovaUI/Canvas/ArrowGestures.h>
#include <ArsNovaUI/Canvas/ArrowManager.h>
#include <ArsNovaUI/Canvas/BoxSelectionGestures.h>
#include <ArsNovaUI/Canvas/CanvasArrow.h>
#include <ArsNovaUI/Canvas/CanvasController.h>
#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasHitTester.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include <ArsNovaUI/Canvas/CanvasTreeListener.h>
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <ArsNovaUI/Canvas/FrameClock.h>
#include <ArsNovaUI/Canvas/GridMultiplier.h>
#include <ArsNovaUI/Canvas/NodeGestures.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <ArsNovaUI/Canvas/PanZoom.h>
#include <ArsNovaUI/Editors/CaptionLabel.h>
#include <ArsNovaUI/Editors/FileLabel.h>
#include <ArsNovaUI/Editors/FilePage.h>
#include <ArsNovaUI/Editors/Formats/ValueFormat.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Editors/LogConsoleView.h>
#include <ArsNovaUI/Editors/ValueEditor.h>
#include <ArsNovaUI/LabelPanel.h>
#include <ArsNovaUI/Menus/ColourSelector.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Menus/Dialog.h>
#include <ArsNovaUI/Menus/ItemSelector.h>
#include <ArsNovaUI/Menus/MenuFieldRow.h>
#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/OwnedWindows.h>
#include <ArsNovaUI/PanelResizer.h>
#include <ArsNovaUI/PianoKeyboard.h>
#include <ArsNovaUI/PopupWindow.h>
#include <ArsNovaUI/RowList.h>
#include <ArsNovaUI/ScaledView.h>
#include <ArsNovaUI/Terminal/PtySession.h>
#include <ArsNovaUI/Terminal/TerminalEmulator.h>
#include <ArsNovaUI/Terminal/TerminalSession.h>
#include <ArsNovaUI/Terminal/TerminalView.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/CustomTextCaret.h>
#include <ArsNovaUI/Theme/Icon.h>
#include <ArsNovaUI/Theme/IconLibrary.h>
#include <ArsNovaUI/Theme/Theme.h>

/*
    JuceInterface is what the editor side of the program may use from its libraries: everything
    JuceProcessor gives the processor, which it imports and passes on, plus JUCE's interface
    modules (gui_basics and gui_extra) and every ArsNovaUI header. The build compiles it once as a
    header unit, and a file of the editor, the plugin or a test that opens a window takes it with
    `import "Libraries/JuceInterface.h";`, which carries JUCE's macros and constants as well as its
    declarations.

    The processor never imports this header, so a processor file that names a component or an
    ArsNovaUI class fails to compile.
*/
