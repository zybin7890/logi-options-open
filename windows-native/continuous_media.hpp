#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace pointer_gesture
{
enum class MediaDirection
{
    left = 1,
    right,
    up,
    down
};

// Local raw-count adaptation of the two-stage media gesture. No timer-driven
// repeat: every direction action requires fresh motion after the start gate.
class ContinuousMedia
{
    enum class Axis
    {
        none,
        horizontal,
        vertical
    };
    Axis          axis_{};
    int           x_{}, y_{};
    bool          engaged_{}, cooling_{};
    std::uint64_t last_horizontal_{};

public:
    void reset ()
    {
        *this = {};
    }
    bool engaged () const
    {
        return engaged_;
    }
    std::optional<MediaDirection> move ( int x, int y, std::uint64_t now, int start_threshold, int action_threshold )
    {
        if ( cooling_ )
        {
            if ( now - last_horizontal_ < 400 )
                return {};
            cooling_ = false;
        }
        x_ = std::clamp ( x_ + x, -100000, 100000 );
        y_ = std::clamp ( y_ + y, -100000, 100000 );
        if ( axis_ == Axis::none )
        {
            if ( std::abs ( x_ ) > std::abs ( y_ ) && std::abs ( x_ ) >= start_threshold )
                axis_ = Axis::horizontal;
            else if ( std::abs ( y_ ) > std::abs ( x_ ) && std::abs ( y_ ) >= start_threshold )
                axis_ = Axis::vertical;
            else
                return {};
            engaged_ = true;
            x_ = y_ = 0;
            return {}; // Starting an axis never emits the direction action.
        }
        const int distance = axis_ == Axis::horizontal ? x_ : y_;
        if ( std::abs ( distance ) <= action_threshold )
            return {};
        const bool horizontal = axis_ == Axis::horizontal;
        const auto direction  = horizontal ? ( distance < 0 ? MediaDirection::left : MediaDirection::right )
                                           : ( distance < 0 ? MediaDirection::up : MediaDirection::down );
        if ( horizontal )
        {
            last_horizontal_ = now;
            cooling_         = true;
        }
        axis_ = Axis::none;
        x_ = y_ = 0; // directionLocked=false: restart recognition.
        return direction;
    }
};

enum class PresetKind
{
    zoom_rotate       = 1,
    app_nav           = 2,
    virtual_desktops  = 3,
    window_management = 4,
    arrange_windows   = 5,
    pan               = 6,
    media             = 7
};

inline constexpr std::string_view preset_token ( PresetKind kind ) noexcept
{
    switch ( kind )
    {
    case PresetKind::zoom_rotate:
        return "GestureZoomRotate";
    case PresetKind::app_nav:
        return "GestureAppNav";
    case PresetKind::virtual_desktops:
        return "GestureVirtualDesktops";
    case PresetKind::window_management:
        return "GestureWindowManagement";
    case PresetKind::arrange_windows:
        return "GestureArrangeWindows";
    case PresetKind::pan:
        return "Pan";
    case PresetKind::media:
        return "GestureMedia";
    }
    return {};
}

// Default direction tokens matching official Options+ 3.10.1050079 card_presets_win.json.
// direction: 0=tap, 1=left, 2=right, 3=up, 4=down.
inline constexpr std::string_view preset_default_token ( PresetKind kind, int direction ) noexcept
{
    switch ( kind )
    {
    case PresetKind::zoom_rotate:
        switch ( direction )
        {
        case 0:
            return "ZoomReset";
        case 1:
            return "RotateLeft";
        case 2:
            return "RotateRight";
        case 3:
            return "ZoomIn";
        case 4:
            return "ZoomOut";
        default:
            return {};
        }
    case PresetKind::app_nav:
        switch ( direction )
        {
        case 0:
            return "Alt+Tab";
        case 1:
            return "Alt+Shift+Tab";
        case 2:
            return "Alt+Tab";
        case 3:
            return "Win";
        case 4:
            return "Win+D";
        default:
            return {};
        }
    case PresetKind::virtual_desktops:
        switch ( direction )
        {
        case 0:
            return "Win+Tab";
        case 1:
            return "Ctrl+Win+Left";
        case 2:
            return "Ctrl+Win+Right";
        case 3:
            return "Win";
        case 4:
            return "Win+D";
        default:
            return {};
        }
    case PresetKind::window_management:
        switch ( direction )
        {
        case 0:
            return "Alt+Tab";
        case 1:
            return "Win+Left";
        case 2:
            return "Win+Right";
        case 3:
            return "Maximize";
        case 4:
            return "Win+D";
        default:
            return {};
        }
    case PresetKind::arrange_windows:
        switch ( direction )
        {
        case 0:
            return "Alt+Tab";
        case 1:
            return "Win+Left";
        case 2:
            return "Win+Right";
        case 3:
            return "Maximize";
        case 4:
            return "Minimize";
        default:
            return {};
        }
    case PresetKind::pan:
        switch ( direction )
        {
        case 0:
            return "MouseMiddle";
        case 1:
            return "ScrollLeft";
        case 2:
            return "ScrollRight";
        case 3:
            return "ScrollUp";
        case 4:
            return "ScrollDown";
        default:
            return {};
        }
    case PresetKind::media:
        switch ( direction )
        {
        case 0:
            return "PlayPause";
        case 1:
            return "PreviousTrack";
        case 2:
            return "NextTrack";
        case 3:
            return "VolumeUp";
        case 4:
            return "VolumeDown";
        default:
            return {};
        }
    }
    return {};
}

// Multi-preset continuous pointer gesture state machine implementing direction locking
// (e.g., Zoom/Rotate) and per-preset cooldown gating aligned with Options+ 3.10.1050079
// card_presets_win.json gestureInfo durations.
class ContinuousPreset
{
    enum class Axis
    {
        none,
        horizontal,
        vertical
    };
    PresetKind    kind_{ PresetKind::zoom_rotate };
    Axis          locked_axis_{ Axis::none };
    int           x_{}, y_{};
    bool          engaged_{};
    std::uint64_t last_action_ms_{};

public:
    void start ( PresetKind kind )
    {
        *this = {};
        kind_ = kind;
    }
    void reset ()
    {
        *this = {};
    }
    PresetKind kind () const
    {
        return kind_;
    }
    bool engaged () const
    {
        return engaged_;
    }
    bool direction_locked () const
    {
        return kind_ == PresetKind::zoom_rotate || kind_ == PresetKind::app_nav
            || kind_ == PresetKind::window_management || kind_ == PresetKind::arrange_windows;
    }
    // Cooldown in ms derived from Options+ gestureInfo pauseBetweenActionsMs/actionDuration.
    std::uint64_t cooldown_ms ( int direction = 0 ) const
    {
        const bool horizontal = ( direction == 1 || direction == 2 );
        switch ( kind_ )
        {
        case PresetKind::app_nav:
            return horizontal ? 100 : 300;
        case PresetKind::media:
            return horizontal ? 400 : 0;
        case PresetKind::pan:
            return 0;
        case PresetKind::zoom_rotate:
        case PresetKind::virtual_desktops:
        case PresetKind::window_management:
        case PresetKind::arrange_windows:
            return 300;
        }
        return 300;
    }

    // Returns 1=left, 2=right, 3=up, 4=down (matching Gesture enum values).
    std::optional<int> move ( int x, int y, std::uint64_t now, int start_threshold, int action_threshold )
    {
        x_                   = std::clamp ( x_ + x, -100000, 100000 );
        y_                   = std::clamp ( y_ + y, -100000, 100000 );
        const bool lock_axis = direction_locked ();

        if ( !engaged_ )
        {
            if ( std::abs ( x_ ) >= start_threshold && std::abs ( x_ ) >= std::abs ( y_ ) )
            {
                engaged_ = true;
                if ( lock_axis )
                    locked_axis_ = Axis::horizontal;
                const int dir = x_ < 0 ? 1 : 2;
                x_ = y_         = 0;
                last_action_ms_ = now;
                return dir;
            }
            if ( std::abs ( y_ ) >= start_threshold && std::abs ( y_ ) > std::abs ( x_ ) )
            {
                engaged_ = true;
                if ( lock_axis )
                    locked_axis_ = Axis::vertical;
                const int dir = y_ < 0 ? 3 : 4;
                x_ = y_         = 0;
                last_action_ms_ = now;
                return dir;
            }
            return std::nullopt;
        }

        const auto active_cooldown =
            cooldown_ms ( locked_axis_ == Axis::horizontal ? 1 : ( locked_axis_ == Axis::vertical ? 3 : 0 ) );
        if ( active_cooldown > 0 && now - last_action_ms_ < active_cooldown )
        {
            if ( lock_axis )
            {
                if ( locked_axis_ == Axis::horizontal )
                    y_ = 0;
                else if ( locked_axis_ == Axis::vertical )
                    x_ = 0;
            }
            return std::nullopt;
        }

        if ( lock_axis && locked_axis_ == Axis::horizontal )
        {
            if ( std::abs ( x_ ) >= action_threshold )
            {
                const int dir = x_ < 0 ? 1 : 2;
                x_ = y_         = 0;
                last_action_ms_ = now;
                return dir;
            }
            return std::nullopt;
        }
        if ( lock_axis && locked_axis_ == Axis::vertical )
        {
            if ( std::abs ( y_ ) >= action_threshold )
            {
                const int dir = y_ < 0 ? 3 : 4;
                x_ = y_         = 0;
                last_action_ms_ = now;
                return dir;
            }
            return std::nullopt;
        }

        if ( std::abs ( x_ ) >= action_threshold && std::abs ( x_ ) >= std::abs ( y_ ) )
        {
            const int  dir    = x_ < 0 ? 1 : 2;
            const auto dir_cd = cooldown_ms ( dir );
            if ( dir_cd > 0 && now - last_action_ms_ < dir_cd )
                return std::nullopt;
            x_ = y_         = 0;
            last_action_ms_ = now;
            return dir;
        }
        if ( std::abs ( y_ ) >= action_threshold && std::abs ( y_ ) > std::abs ( x_ ) )
        {
            const int  dir    = y_ < 0 ? 3 : 4;
            const auto dir_cd = cooldown_ms ( dir );
            if ( dir_cd > 0 && now - last_action_ms_ < dir_cd )
                return std::nullopt;
            x_ = y_         = 0;
            last_action_ms_ = now;
            return dir;
        }
        return std::nullopt;
    }
};
} // namespace pointer_gesture
