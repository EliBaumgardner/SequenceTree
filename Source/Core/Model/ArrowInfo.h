#pragma once

#include <algorithm>
#include <cmath>

#include "NodeInfo.h"

/*
    The settings of one arrow as a plain value, and the two rules that turn an arrow's length into
    music. An arrow's horizontal and vertical extent can each be bound to pitch, to duration or to
    nothing, and each direction holds what one grid space means: a number of milliseconds when it
    is bound to duration and a whole number of semitones when it is bound to pitch. A grid space is
    one cell of the graph grid at 1x. Its duration is the distance along every direction bound to
    duration, capped at an hour, unless the user typed a fixed duration; its pitch change is the
    whole grid spaces along every direction bound to pitch, rising as the arrow points up. The
    settings also hold the arrow's type, whether an arrow into a modulator is synced, and how long
    the note the arrow times sounds as a share of that duration: 1 sounds until the next note,
    less ends it early and more lets it ring over the next one, while the walk keeps the arrow's
    timing either way.

    ArrowBindingOps keeps the settings in the saved graph, and the canvas, the audio model and the
    clipboard use the two conversions.
*/

namespace ArrowInfo
{

enum class Type    { Node   = 0, Traversal = 2, CrossRootTree = 3, StepIntoTree = 4 };
enum class Binding { NoBind = 0, PitchBind = 1, DurationBind  = 2 };

inline constexpr int    defaultMillisecondsPerSpace = 250;
inline constexpr int    defaultSemitonesPerSpace    = 1;

inline constexpr int    minimumMillisecondsPerSpace = 1;
inline constexpr int    minimumSemitonesPerSpace    = 1;

inline constexpr int    maximumMillisecondsPerSpace = 60000;
inline constexpr int    maximumSemitonesPerSpace    = 24;

inline constexpr int    noDurationOverride    = -1;

inline constexpr double maximumSemitoneOffset = 127.0;

inline constexpr double defaultDurationRatio = 1.0;
inline constexpr double minimumDurationRatio = 0.0;

inline constexpr float pixelsPerGridSpace = 100.0f;

struct Settings {
    Type type = Type::Node;

    Binding xBinding = Binding::DurationBind;
    Binding yBinding = Binding::PitchBind;

    int xMillisecondsPerSpace = defaultMillisecondsPerSpace;
    int yMillisecondsPerSpace = defaultMillisecondsPerSpace;

    int xSemitonesPerSpace = defaultSemitonesPerSpace;
    int ySemitonesPerSpace = defaultSemitonesPerSpace;

    int durationOverride = noDurationOverride;

    double durationRatio = defaultDurationRatio;

    bool isSynced = true;

    static bool bindsTo(const Settings& info, Binding binding)
    {
        return info.xBinding == binding || info.yBinding == binding;
    }

    static double durationFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        double milliseconds = 0.0;

        if (info.durationOverride != noDurationOverride) {
            return std::clamp<double>(info.durationOverride, 0.0, NodeInfo::maximumDurationMs);
        }

        if (info.xBinding == Binding::DurationBind) {
            milliseconds += std::abs(offsetX) / pixelsPerGridSpace * info.xMillisecondsPerSpace;
        }

        if (info.yBinding == Binding::DurationBind) {
            milliseconds += std::abs(offsetY) / pixelsPerGridSpace * info.yMillisecondsPerSpace;
        }

        const double durationMs = std::min(milliseconds, NodeInfo::maximumDurationMs);

        return durationMs;
    }

    static int pitchOffsetFromDelta(const Settings& info, int deltaX, int deltaY)
    {
        const double offsetX = deltaX;
        const double offsetY = deltaY;

        double semitones = 0.0;

        if (info.xBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetX / pixelsPerGridSpace);

            semitones += wholeGridSpaces * info.xSemitonesPerSpace;
        }

        if (info.yBinding == Binding::PitchBind) {
            const double wholeGridSpaces = std::round(offsetY / pixelsPerGridSpace);

            semitones -= wholeGridSpaces * info.ySemitonesPerSpace;
        }

        const double clampedSemitones = std::clamp(semitones, -maximumSemitoneOffset, maximumSemitoneOffset);

        return static_cast<int>(std::round(clampedSemitones));
    }
};

}
