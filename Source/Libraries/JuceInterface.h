#pragma once

import std;

export import "Libraries/JuceProcessor.h";

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <UI/Bars/Bar.h>
#include <UI/Bars/BottomDrawer.h>
#include <UI/Bars/PathBar.h>
#include <UI/Bars/TabBar.h>
#include <UI/Buttons/ButtonPane.h>
#include <UI/Buttons/IconButton.h>
#include <UI/Buttons/ToggleSwitch.h>
#include <UI/Buttons/ValueSlider.h>
#include <UI/Canvas/ArrowAnimation.h>
#include <UI/Canvas/ArrowGestures.h>
#include <UI/Canvas/ArrowManager.h>
#include <UI/Canvas/BoxSelectionGestures.h>
#include <UI/Canvas/CanvasArrow.h>
#include <UI/Canvas/CanvasController.h>
#include <UI/Canvas/CanvasDocument.h>
#include <UI/Canvas/CanvasHitTester.h>
#include <UI/Canvas/CanvasNode.h>
#include <UI/Canvas/CanvasTreeListener.h>
#include <UI/Canvas/DynamicPort.h>
#include <UI/Canvas/EditCanvas.h>
#include <UI/Canvas/FrameClock.h>
#include <UI/Canvas/GridMultiplier.h>
#include <UI/Canvas/NodeGestures.h>
#include <UI/Canvas/NodeManager.h>
#include <UI/Canvas/PanZoom.h>
#include <UI/Editors/CaptionLabel.h>
#include <UI/Editors/FileLabel.h>
#include <UI/Editors/FilePage.h>
#include <UI/Editors/Formats/ValueFormat.h>
#include <UI/Editors/LabeledEditor.h>
#include <UI/Editors/LogConsoleView.h>
#include <UI/Editors/ValueEditor.h>
#include <UI/LabelPanel.h>
#include <UI/Menus/ColourSelector.h>
#include <UI/Menus/ContextMenu.h>
#include <UI/Menus/Dialog.h>
#include <UI/Menus/ItemSelector.h>
#include <UI/Menus/MenuFieldRow.h>
#include <UI/Menus/SettingsMenu.h>
#include <UI/OwnedWindows.h>
#include <UI/PanelResizer.h>
#include <UI/PianoKeyboard.h>
#include <UI/PopupWindow.h>
#include <UI/RowList.h>
#include <UI/ScaledView.h>
#include <UI/Terminal/PtySession.h>
#include <UI/Terminal/TerminalEmulator.h>
#include <UI/Terminal/TerminalSession.h>
#include <UI/Terminal/TerminalView.h>
#include <UI/Theme/CustomLookAndFeel.h>
#include <UI/Theme/CustomTextCaret.h>
#include <UI/Theme/Icon.h>
#include <UI/Theme/IconLibrary.h>
#include <UI/Theme/Theme.h>

/*
    JuceInterface is what the editor side of the program may use from its libraries: everything
    JuceProcessor gives the processor, which it imports and passes on, plus JUCE's interface
    modules (gui_basics and gui_extra) and every KitUI header. The build compiles it once as a
    header unit, and a file of the editor, the plugin or a test that opens a window takes it with
    `import "Libraries/JuceInterface.h";`, which carries JUCE's macros and constants as well as its
    declarations.

    The processor never imports this header, so a processor file that names a component or an
    KitUI class fails to compile.
*/
