#pragma once

#include <charconv>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace loo_linux
{

struct UiPrefs
{
    bool        close_to_tray{ false };
    bool        hud_notifications{ true };
    bool        flow_enabled{ false };
    bool        flow_share_clipboard{ true };
    bool        flow_hold_ctrl{ false };
    bool        flow_edge_corners{ true };
    std::string flow_pin;
    unsigned    flow_port{ 59835 };
    unsigned    flow_udp_port{ 59836 };
    std::string flow_peer_host;
    unsigned    flow_peer_port{ 59835 };
    std::string flow_peer_edge{ "right" };
    unsigned    flow_peer_slot{ 2 };
    std::string log_level{ "info" };
};

enum class LogLevel : unsigned
{
    off   = 0,
    error = 1,
    info  = 2,
    debug = 3
};

inline LogLevel parse_log_level ( std::string_view v )
{
    if ( v == "off" )
        return LogLevel::off;
    if ( v == "error" )
        return LogLevel::error;
    if ( v == "info" )
        return LogLevel::info;
    if ( v == "debug" )
        return LogLevel::debug;
    return LogLevel::info;
}

inline bool is_valid_log_level ( std::string_view v )
{
    return v == "off" || v == "error" || v == "info" || v == "debug";
}

inline std::string_view log_level_name ( LogLevel level )
{
    switch ( level )
    {
    case LogLevel::off:
        return "off";
    case LogLevel::error:
        return "error";
    case LogLevel::info:
        return "info";
    case LogLevel::debug:
        return "debug";
    }
    return "info";
}

inline std::filesystem::path ui_prefs_path_for ( const std::filesystem::path& mappings_path )
{
    if ( mappings_path.empty () )
        return {};
    return mappings_path.parent_path () / "ui-settings.ini";
}

namespace detail
{
inline std::string_view trim_pref ( std::string_view text )
{
    const auto first = text.find_first_not_of ( " \t\r\n" );
    if ( first == std::string_view::npos )
        return {};
    const auto last = text.find_last_not_of ( " \t\r\n" );
    return text.substr ( first, last - first + 1 );
}

inline bool parse_bool_pref ( std::string_view v, bool fallback )
{
    if ( v == "1" || v == "true" || v == "yes" || v == "on" )
        return true;
    if ( v == "0" || v == "false" || v == "no" || v == "off" )
        return false;
    return fallback;
}

inline unsigned parse_uint_pref ( std::string_view v, unsigned fallback, unsigned lo, unsigned hi )
{
    unsigned   out{};
    const auto res = std::from_chars ( v.data (), v.data () + v.size (), out );
    if ( v.empty () || res.ec != std::errc{} || res.ptr != v.data () + v.size () )
        return fallback;
    if ( out < lo || out > hi )
        return fallback;
    return out;
}
} // namespace detail

inline UiPrefs parse_ui_prefs ( std::string_view content )
{
    UiPrefs prefs;
    while ( !content.empty () )
    {
        const auto nl   = content.find ( '\n' );
        auto       line = detail::trim_pref ( content.substr ( 0, nl ) );
        content         = ( nl == std::string_view::npos ) ? std::string_view{} : content.substr ( nl + 1 );
        if ( line.empty () || line[ 0 ] == '#' || line[ 0 ] == ';' || line[ 0 ] == '[' )
            continue;
        const auto eq = line.find ( '=' );
        if ( eq == std::string_view::npos )
            continue;
        const auto key = detail::trim_pref ( line.substr ( 0, eq ) );
        const auto val = detail::trim_pref ( line.substr ( eq + 1 ) );
        if ( key == "close_to_tray" )
            prefs.close_to_tray = detail::parse_bool_pref ( val, prefs.close_to_tray );
        else if ( key == "hud_notifications" )
            prefs.hud_notifications = detail::parse_bool_pref ( val, prefs.hud_notifications );
        else if ( key == "flow_enabled" )
            prefs.flow_enabled = detail::parse_bool_pref ( val, prefs.flow_enabled );
        else if ( key == "flow_share_clipboard" )
            prefs.flow_share_clipboard = detail::parse_bool_pref ( val, prefs.flow_share_clipboard );
        else if ( key == "flow_hold_ctrl" )
            prefs.flow_hold_ctrl = detail::parse_bool_pref ( val, prefs.flow_hold_ctrl );
        else if ( key == "flow_edge_corners" )
            prefs.flow_edge_corners = detail::parse_bool_pref ( val, prefs.flow_edge_corners );
        else if ( key == "flow_pin" )
            prefs.flow_pin = std::string ( val );
        else if ( key == "flow_port" )
            prefs.flow_port = detail::parse_uint_pref ( val, prefs.flow_port, 1024, 65535 );
        else if ( key == "flow_udp_port" )
            prefs.flow_udp_port = detail::parse_uint_pref ( val, prefs.flow_udp_port, 1024, 65535 );
        else if ( key == "flow_peer_host" )
            prefs.flow_peer_host = std::string ( val );
        else if ( key == "flow_peer_port" )
            prefs.flow_peer_port = detail::parse_uint_pref ( val, prefs.flow_peer_port, 1, 65535 );
        else if ( key == "flow_peer_edge" )
        {
            if ( val == "left" || val == "right" || val == "top" || val == "bottom" )
                prefs.flow_peer_edge = std::string ( val );
        }
        else if ( key == "flow_peer_slot" )
            prefs.flow_peer_slot = detail::parse_uint_pref ( val, prefs.flow_peer_slot, 1, 3 );
        else if ( key == "log_level" && is_valid_log_level ( val ) )
            prefs.log_level = std::string ( val );
    }
    return prefs;
}

inline std::string serialize_ui_prefs ( const UiPrefs& prefs )
{
    std::string out = "[ui]\n";
    out += std::string ( "close_to_tray=" ) + ( prefs.close_to_tray ? "1\n" : "0\n" );
    out += std::string ( "hud_notifications=" ) + ( prefs.hud_notifications ? "1\n" : "0\n" );
    out += "\n[flow]\n";
    out += std::string ( "flow_enabled=" ) + ( prefs.flow_enabled ? "1\n" : "0\n" );
    out += std::string ( "flow_share_clipboard=" ) + ( prefs.flow_share_clipboard ? "1\n" : "0\n" );
    out += std::string ( "flow_hold_ctrl=" ) + ( prefs.flow_hold_ctrl ? "1\n" : "0\n" );
    out += std::string ( "flow_edge_corners=" ) + ( prefs.flow_edge_corners ? "1\n" : "0\n" );
    out += "flow_pin=" + prefs.flow_pin + "\n";
    out += "flow_port=" + std::to_string ( prefs.flow_port ) + "\n";
    out += "flow_udp_port=" + std::to_string ( prefs.flow_udp_port ) + "\n";
    out += "flow_peer_host=" + prefs.flow_peer_host + "\n";
    out += "flow_peer_port=" + std::to_string ( prefs.flow_peer_port ) + "\n";
    out += "flow_peer_edge=" + prefs.flow_peer_edge + "\n";
    out += "flow_peer_slot=" + std::to_string ( prefs.flow_peer_slot ) + "\n";
    out += "log_level=" + std::string ( is_valid_log_level ( prefs.log_level ) ? prefs.log_level : "info" ) + "\n";
    return out;
}

inline UiPrefs load_ui_prefs ( const std::filesystem::path& path )
{
    std::ifstream in ( path, std::ios::binary );
    if ( !in )
        return {};
    std::string text ( ( std::istreambuf_iterator<char> ( in ) ), {} );
    return parse_ui_prefs ( text );
}

inline bool save_ui_prefs ( const std::filesystem::path& path, const UiPrefs& prefs )
{
    if ( path.empty () )
        return false;
    std::error_code ec;
    if ( path.has_parent_path () )
        std::filesystem::create_directories ( path.parent_path (), ec );
    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out ( tmp, std::ios::binary | std::ios::trunc );
        const auto    text = serialize_ui_prefs ( prefs );
        out.write ( text.data (), static_cast<std::streamsize> ( text.size () ) );
        if ( !out )
            return false;
    }
    std::filesystem::rename ( tmp, path, ec );
    return !ec;
}

} // namespace loo_linux
