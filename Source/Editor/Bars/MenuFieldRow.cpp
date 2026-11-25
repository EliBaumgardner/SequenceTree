#include "MenuFieldRow.h"

MenuFieldRow::MenuFieldRow(juce::UndoManager& undoManager)
    : ArsNovaUI::LabeledEditor(undoManager)
{
    label.fontHeight     = ArsNovaUI::Theme::labelFontHeight;
    editor.wheelResponse = ArsNovaUI::ValueEditor::WheelResponse::StepValue;
    editor.backdrop      = ArsNovaUI::ValueEditor::Backdrop::None;
    editor.setFontHeight(ArsNovaUI::Theme::labelFontHeight);
}

void MenuFieldRow::resized()
{
    juce::Rectangle<int> labelArea = getLocalBounds().withTrimmedLeft(labelInset).withTrimmedRight(edgeInset);

    const juce::Rectangle<int> controlArea = labelArea.removeFromRight(controlWidth);
    const juce::Rectangle<int> editorArea  = controlArea.withSizeKeepingCentre(controlWidth, controlHeight);

    label.setBounds(labelArea);
    editor.setBounds(editorArea);
}
