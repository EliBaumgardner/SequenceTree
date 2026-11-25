#include "BindPane.h"
#include <ArsNovaUI/Menus/ContextMenu.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

BindPane::BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager)
    : canvasSettings(canvasSettings),
      xAxis         { nullptr, MenuFieldRow(undoManager), ValueTreeIdentifiers::ArrowXBinding, ValueTreeIdentifiers::ArrowXMultiplier, ValueTreeIdentifiers::ArrowXTarget },
      yAxis         { nullptr, MenuFieldRow(undoManager), ValueTreeIdentifiers::ArrowYBinding, ValueTreeIdentifiers::ArrowYMultiplier, ValueTreeIdentifiers::ArrowYTarget }
{
    configureAxis(xAxis, "X");
    configureAxis(yAxis, "Y");

    this->canvasSettings.addListener(this);
}

BindPane::~BindPane()
{
    canvasSettings.removeListener(this);
}

void BindPane::configureAxis(BindAxis& axis, const juce::String& text)
{
    axis.button               = &addButton(text + " Binding", [this, &axis]() { toggleAxis(axis); });
    axis.button->onRightClick = [this, &axis]() { showAxisMenu(axis); };
    axis.button->state.look   = ArsNovaUI::ButtonState::Look::Raised;
    axis.button->setText(text);

    auto multiplierFormat = std::make_unique<ArsNovaUI::NumberFormat>(minimumBindMultiplier, maximumBindMultiplier, ArsNovaUI::ValueFormat::editableDecimalPlaces);

    multiplierFormat->suffix             = "x";
    multiplierFormat->keepsTrailingZeros = true;

    axis.multiplierField.label.setText("multiplier", juce::dontSendNotification);

    axis.multiplierField.editor.setFormat(std::move(multiplierFormat));

    axis.multiplierField.editor.boundValue.referTo(canvasSettings.getPropertyAsValue(axis.multiplierProperty, nullptr));

    axis.multiplierField.editor.onValueChange = [&axis]() {
        const double entered = axis.multiplierField.editor.boundValue.getValue();
        const double snapped = std::round(entered / bindMultiplierInterval) * bindMultiplierInterval;

        if (! juce::approximatelyEqual(entered, snapped)) {
            axis.multiplierField.editor.boundValue.setValue(snapped);
        }
    };

    valueTreePropertyChanged(canvasSettings, axis.bindingProperty);
}

void BindPane::toggleAxis(BindAxis& axis)
{
    const int storedBinding = canvasSettings.getProperty(axis.bindingProperty);
    const int storedTarget  = canvasSettings.getProperty(axis.targetProperty);
    const int noBinding     = static_cast<int>(ArrowInfo::Binding::NoBind);

    int toggledBinding = noBinding;

    if (storedBinding == noBinding) {
        toggledBinding = storedTarget;
    }

    canvasSettings.setProperty(axis.bindingProperty, toggledBinding, nullptr);
}

void BindPane::showAxisMenu(BindAxis& axis)
{
    const int storedBinding = canvasSettings.getProperty(axis.bindingProperty);

    ArsNovaUI::ContextMenu menu;

    for (const BindTarget& target : bindTargets) {
        const int targetBinding = static_cast<int>(target.binding);

        const bool isChecked = storedBinding == targetBinding;

        menu.addItem(target.label, ArsNovaUI::ContextMenu::ItemKind::Toggle, [this, &axis, targetBinding]() {
            canvasSettings.setProperty(axis.targetProperty,  targetBinding, nullptr);
            canvasSettings.setProperty(axis.bindingProperty, targetBinding, nullptr);
        }, true, isChecked);
    }

    menu.addSeparator();

    menu.addComponent(axis.multiplierField, ArsNovaUI::Theme::menuContentWidth, ArsNovaUI::Theme::popupMenuItemHeight);

    menu.show(*axis.button);
}

void BindPane::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree != canvasSettings) {
        return;
    }

    for (BindAxis* axis : { &xAxis, &yAxis }) {
        if (property == axis->bindingProperty) {
            const int storedBinding = canvasSettings.getProperty(property);

            const bool isBound = static_cast<ArrowInfo::Binding>(storedBinding) != ArrowInfo::Binding::NoBind;

            axis->button->setSelected(isBound);
        }
    }
}
