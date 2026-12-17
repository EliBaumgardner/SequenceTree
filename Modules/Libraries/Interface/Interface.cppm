module;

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
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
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
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include <ArsNovaUI/Theme/Theme.h>
#include <ArsNovaUI/Theme/Visuals.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

export module SequenceTree.Interface;

export import SequenceTree.Libraries;

/*
    SequenceTree.Interface exports the names of JUCE's interface modules (gui_basics and
    gui_extra) and of every ArsNovaUI header, and re-exports SequenceTree.Libraries. The
    editor and the plugin import it; the processor's rank in cmake/layers.json keeps it out
    of the processor.

    cmake/GenerateLibraryModules.py writes this file from the headers. Run it again after
    moving JUCE or ArsNovaUI rather than editing the names here.
*/

export namespace ArsNovaUI
{
using ArsNovaUI::ArrowAnimation;
using ArsNovaUI::ArrowGeometry;
using ArsNovaUI::ArrowGestures;
using ArsNovaUI::ArrowLabel;
using ArsNovaUI::ArrowManager;
using ArsNovaUI::ArrowTrail;
using ArsNovaUI::ArrowVisual;
using ArsNovaUI::Bar;
using ArsNovaUI::BottomDrawer;
using ArsNovaUI::BoxSelectionGestures;
using ArsNovaUI::ButtonPane;
using ArsNovaUI::ButtonState;
using ArsNovaUI::CanvasArrow;
using ArsNovaUI::CanvasController;
using ArsNovaUI::CanvasDocument;
using ArsNovaUI::CanvasGrid;
using ArsNovaUI::CanvasHitTester;
using ArsNovaUI::CanvasIdentifiers;
using ArsNovaUI::CanvasNode;
using ArsNovaUI::CanvasTreeListener;
using ArsNovaUI::CaptionLabel;
using ArsNovaUI::ColourPicker;
using ArsNovaUI::ColourSelector;
using ArsNovaUI::ContextMenu;
using ArsNovaUI::CustomLookAndFeel;
using ArsNovaUI::CustomTextCaret;
using ArsNovaUI::Dialog;
using ArsNovaUI::DualIntFormat;
using ArsNovaUI::DynamicPort;
using ArsNovaUI::EditCanvas;
using ArsNovaUI::FileLabel;
using ArsNovaUI::FilePage;
using ArsNovaUI::FrameClock;
using ArsNovaUI::GlyphPaint;
using ArsNovaUI::GreekLetterFormat;
using ArsNovaUI::GridMultiplier;
using ArsNovaUI::Icon;
using ArsNovaUI::IconButton;
using ArsNovaUI::IconColour;
using ArsNovaUI::IconLayer;
using ArsNovaUI::IconLibrary;
using ArsNovaUI::InputRestrictions;
using ArsNovaUI::InterfaceIdentifiers;
using ArsNovaUI::ItemSelector;
using ArsNovaUI::LabelPanel;
using ArsNovaUI::LabeledEditor;
using ArsNovaUI::LogConsoleView;
using ArsNovaUI::MenuFieldRow;
using ArsNovaUI::NodeGestures;
using ArsNovaUI::NodeManager;
using ArsNovaUI::NodeVisual;
using ArsNovaUI::NumberFormat;
using ArsNovaUI::PanZoom;
using ArsNovaUI::PanelResizer;
using ArsNovaUI::ParsedValue;
using ArsNovaUI::PathBar;
using ArsNovaUI::PianoKeyboard;
using ArsNovaUI::PitchFormat;
using ArsNovaUI::PopupWindow;
using ArsNovaUI::PopupWindowLauncher;
using ArsNovaUI::PtySession;
using ArsNovaUI::RowList;
using ArsNovaUI::ScaledView;
using ArsNovaUI::SettingsMenu;
using ArsNovaUI::SymbolMark;
using ArsNovaUI::SymbolStroke;
using ArsNovaUI::TabBar;
using ArsNovaUI::TerminalEmulator;
using ArsNovaUI::TerminalSession;
using ArsNovaUI::TerminalView;
using ArsNovaUI::TextFormat;
using ArsNovaUI::TextPurpose;
using ArsNovaUI::Theme;
using ArsNovaUI::ToggleSwitch;
using ArsNovaUI::ValueBinding;
using ArsNovaUI::ValueEditor;
using ArsNovaUI::ValueFormat;
using ArsNovaUI::ValueSlider;
}

export namespace ArsNovaUI::OwnedWindows
{
using ArsNovaUI::OwnedWindows::keepInFront;
using ArsNovaUI::OwnedWindows::release;
using ArsNovaUI::OwnedWindows::show;
}

export namespace juce
{
using juce::AccessibilityActionType;
using juce::AccessibilityActions;
using juce::AccessibilityCellInterface;
using juce::AccessibilityEvent;
using juce::AccessibilityHandler;
using juce::AccessibilityNativeHandle;
using juce::AccessibilityNumericValueInterface;
using juce::AccessibilityRangedNumericValueInterface;
using juce::AccessibilityRole;
using juce::AccessibilityTableInterface;
using juce::AccessibilityTextInterface;
using juce::AccessibilityTextValueInterface;
using juce::AccessibilityValueInterface;
using juce::AccessibleState;
using juce::AlertWindow;
using juce::AnimatedAppComponent;
using juce::AnimatedPosition;
using juce::AppleRemoteDevice;
using juce::ApplicationCommandInfo;
using juce::ApplicationCommandManager;
using juce::ApplicationCommandManagerListener;
using juce::ApplicationCommandTarget;
using juce::ArrowButton;
using juce::BooleanPropertyComponent;
using juce::BorderedComponentBoundsConstrainer;
using juce::BubbleComponent;
using juce::BubbleMessageComponent;
using juce::BurgerMenuComponent;
using juce::Button;
using juce::ButtonPropertyComponent;
using juce::CPlusPlusCodeTokeniser;
using juce::CachedComponentImage;
using juce::CallOutBox;
using juce::CaretComponent;
using juce::ChoicePropertyComponent;
using juce::CodeDocument;
using juce::CodeDocumentLine;
using juce::CodeEditorComponent;
using juce::CodeTokeniser;
using juce::ColourSelector;
using juce::ComboBox;
using juce::CommandID;
using juce::Component;
using juce::ComponentAnimator;
using juce::ComponentBoundsConstrainer;
using juce::ComponentBuilder;
using juce::ComponentDragger;
using juce::ComponentListener;
using juce::ComponentMovementWatcher;
using juce::ComponentPeer;
using juce::ComponentTraverser;
using juce::ConcertinaPanel;
using juce::ContentSharer;
using juce::CppTokeniserFunctions;
using juce::DarkModeSettingListener;
using juce::Desktop;
using juce::DialogWindow;
using juce::DirectoryContentsDisplayComponent;
using juce::DirectoryContentsList;
using juce::Displays;
using juce::DocumentWindow;
using juce::DragAndDropContainer;
using juce::DragAndDropTarget;
using juce::Drawable;
using juce::DrawableButton;
using juce::DrawableComposite;
using juce::DrawableImage;
using juce::DrawablePath;
using juce::DrawableRectangle;
using juce::DrawableShape;
using juce::DrawableText;
using juce::DropShadower;
using juce::ExtraLookAndFeelBaseClasses;
using juce::FileBasedDocument;
using juce::FileBrowserComponent;
using juce::FileBrowserListener;
using juce::FileChooser;
using juce::FileChooserDialogBox;
using juce::FileDragAndDropTarget;
using juce::FileListComponent;
using juce::FilePreviewComponent;
using juce::FileSearchPathListComponent;
using juce::FileTreeComponent;
using juce::FilenameComponent;
using juce::FilenameComponentListener;
using juce::FlexBox;
using juce::FlexItem;
using juce::FocusChangeListener;
using juce::FocusOutline;
using juce::FocusTraverser;
using juce::GlyphArrangement;
using juce::Grid;
using juce::GridItem;
using juce::GroupComponent;
using juce::HyperlinkButton;
using juce::ImageButton;
using juce::ImageComponent;
using juce::ImagePreviewComponent;
using juce::JUCEApplication;
using juce::KeyListener;
using juce::KeyMappingEditorComponent;
using juce::KeyPress;
using juce::KeyPressMappingSet;
using juce::KeyboardFocusTraverser;
using juce::Label;
using juce::LassoComponent;
using juce::LassoSource;
using juce::ListBox;
using juce::ListBoxModel;
using juce::LookAndFeel;
using juce::LookAndFeel_V1;
using juce::LookAndFeel_V2;
using juce::LookAndFeel_V3;
using juce::LookAndFeel_V4;
using juce::LuaTokeniser;
using juce::MarkerList;
using juce::MenuBarComponent;
using juce::MenuBarModel;
using juce::MessageBoxIconType;
using juce::MessageBoxOptions;
using juce::ModalCallbackFunction;
using juce::ModalComponentManager;
using juce::ModifierKeys;
using juce::MouseCursor;
using juce::MouseEvent;
using juce::MouseInactivityDetector;
using juce::MouseInputSource;
using juce::MouseListener;
using juce::MouseWheelDetails;
using juce::MultiChoicePropertyComponent;
using juce::MultiDocumentPanel;
using juce::MultiDocumentPanelWindow;
using juce::NSViewComponent;
using juce::NativeMessageBox;
using juce::NativeScaleFactorNotifier;
using juce::PenDetails;
using juce::PopupMenu;
using juce::PreferencesPanel;
using juce::ProgressBar;
using juce::PropertyComponent;
using juce::PropertyPanel;
using juce::PushNotifications;
using juce::RecentlyOpenedFilesList;
using juce::RelativeCoordinate;
using juce::RelativeCoordinatePositionerBase;
using juce::RelativeParallelogram;
using juce::RelativePoint;
using juce::RelativePointPath;
using juce::RelativeRectangle;
using juce::ResizableBorderComponent;
using juce::ResizableCornerComponent;
using juce::ResizableEdgeComponent;
using juce::ResizableWindow;
using juce::ScopedMessageBox;
using juce::ScrollBar;
using juce::SelectedItemSet;
using juce::SettableTooltipClient;
using juce::ShapeButton;
using juce::SidePanel;
using juce::Slider;
using juce::SliderListener;
using juce::SliderPropertyComponent;
using juce::SplashScreen;
using juce::StretchableLayoutManager;
using juce::StretchableLayoutResizerBar;
using juce::StretchableObjectResizer;
using juce::SystemClipboard;
using juce::SystemTrayIconComponent;
using juce::TabBarButton;
using juce::TabbedButtonBar;
using juce::TabbedComponent;
using juce::TableHeaderComponent;
using juce::TableListBox;
using juce::TableListBoxModel;
using juce::TextButton;
using juce::TextDragAndDropTarget;
using juce::TextEditor;
using juce::TextEditorKeyMapper;
using juce::TextInputTarget;
using juce::TextLayout;
using juce::TextPropertyComponent;
using juce::ThreadWithProgressWindow;
using juce::ToggleButton;
using juce::Toolbar;
using juce::ToolbarButton;
using juce::ToolbarItemComponent;
using juce::ToolbarItemFactory;
using juce::ToolbarItemPalette;
using juce::TooltipClient;
using juce::TooltipWindow;
using juce::TopLevelWindow;
using juce::TreeView;
using juce::TreeViewItem;
using juce::VBlankAttachment;
using juce::Viewport;
using juce::WindowUtils;
using juce::XmlTokeniser;
using juce::createSnapshotOfNativeWindow;
using juce::juce_getCurrentFocusWindow;
using juce::juce_handleXEmbedEvent;
using juce::operator""_fr;
using juce::operator""_px;
}

export namespace juce::AnimatedPositionBehaviours
{
using juce::AnimatedPositionBehaviours::ContinuousWithMomentum;
using juce::AnimatedPositionBehaviours::SnapToPageBoundaries;
}

export namespace juce::LiveConstantEditor
{
using juce::LiveConstantEditor::CustomEditor;
using juce::LiveConstantEditor::LivePropertyEditor;
using juce::LiveConstantEditor::LivePropertyEditorBase;
using juce::LiveConstantEditor::LiveValue;
using juce::LiveConstantEditor::LiveValueBase;
using juce::LiveConstantEditor::ValueList;
using juce::LiveConstantEditor::castToCharPointer;
using juce::LiveConstantEditor::createBoolSlider;
using juce::LiveConstantEditor::createColourEditor;
using juce::LiveConstantEditor::createFloatSlider;
using juce::LiveConstantEditor::createIntegerSlider;
using juce::LiveConstantEditor::getAsCode;
using juce::LiveConstantEditor::getAsString;
using juce::LiveConstantEditor::getValue;
using juce::LiveConstantEditor::intToString;
using juce::LiveConstantEditor::isStringType;
using juce::LiveConstantEditor::parseDouble;
using juce::LiveConstantEditor::parseInt;
}

export namespace juce::StandardApplicationCommandIDs
{
using juce::StandardApplicationCommandIDs::copy;
using juce::StandardApplicationCommandIDs::cut;
using juce::StandardApplicationCommandIDs::del;
using juce::StandardApplicationCommandIDs::deselectAll;
using juce::StandardApplicationCommandIDs::paste;
using juce::StandardApplicationCommandIDs::quit;
using juce::StandardApplicationCommandIDs::redo;
using juce::StandardApplicationCommandIDs::selectAll;
using juce::StandardApplicationCommandIDs::undo;
}

export namespace juce::detail
{
using juce::detail::BoundsChangeListener;
using juce::detail::ComponentHelpers;
using juce::detail::MouseInputSourceImpl;
using juce::detail::MouseInputSourceList;
using juce::detail::PointerState;
using juce::detail::ScopedMessageBoxImpl;
using juce::detail::ToolbarItemDragAndDropOverlayComponent;
using juce::detail::TopLevelWindowManager;
}
