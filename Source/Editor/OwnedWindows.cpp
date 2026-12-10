#include "OwnedWindows.h"

static void attach(ArsNovaUI::PopupWindowLauncher& launcher, juce::Component& origin)
{
    if (launcher.window == nullptr) {
        return;
    }

    OwnedWindows::keepInFront(*launcher.window, origin);

    launcher.window->onClosed = [&launcher, closed = launcher.onClosed]() {
        OwnedWindows::release(launcher);

        if (closed) {
            closed();
        }
    };
}

void OwnedWindows::show(ArsNovaUI::PopupWindowLauncher& launcher, juce::Component& origin)
{
    launcher.show(origin);

    attach(launcher, origin);
}

void OwnedWindows::show(ArsNovaUI::PopupWindowLauncher& launcher, juce::Component& origin, const ArsNovaUI::PopupWindowLauncher::ContentFactory& factory)
{
    release(launcher);

    launcher.show(origin, factory);

    attach(launcher, origin);
}

void OwnedWindows::release(ArsNovaUI::PopupWindowLauncher& launcher)
{
    if (launcher.window != nullptr) {
        release(*launcher.window);
    }
}
