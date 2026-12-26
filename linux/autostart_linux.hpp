#pragma once

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace loo_linux::autostart
{

inline std::filesystem::path default_config_home ()
{
    if ( const char* xdg = std::getenv ( "XDG_CONFIG_HOME" ); xdg && *xdg )
    {
        return std::filesystem::path ( xdg );
    }
    if ( const char* home = std::getenv ( "HOME" ); home && *home )
    {
        return std::filesystem::path ( home ) / ".config";
    }
    throw std::runtime_error ( "HOME or XDG_CONFIG_HOME is required for Linux autostart" );
}

inline std::filesystem::path desktop_entry_path ( const std::filesystem::path& config_home = default_config_home () )
{
    return config_home / "autostart" / "logi-options-open.desktop";
}

inline std::string resolve_gui_executable ()
{
    std::error_code ec;
    const auto      self = std::filesystem::canonical ( "/proc/self/exe", ec );
    if ( !ec )
    {
        if ( self.filename () == "logi-options-open" )
            return self.string ();
        const auto sibling = self.parent_path () / "logi-options-open";
        if ( std::filesystem::is_regular_file ( sibling, ec ) )
            return sibling.string ();
    }
    const std::filesystem::path usr_bin ( "/usr/bin/logi-options-open" );
    if ( std::filesystem::is_regular_file ( usr_bin, ec ) )
        return usr_bin.string ();
    return "logi-options-open";
}

inline std::string quote_exec_arg ( std::string_view path )
{
    if ( path.find_first_of ( " \t\"'\\" ) == std::string_view::npos )
        return std::string ( path );
    std::string out = "\"";
    for ( char ch : path )
    {
        if ( ch == '"' || ch == '\\' )
            out.push_back ( '\\' );
        out.push_back ( ch );
    }
    out.push_back ( '"' );
    return out;
}

inline bool is_enabled ( const std::filesystem::path& config_home = default_config_home () )
{
    const auto      path = desktop_entry_path ( config_home );
    std::error_code ec;
    if ( !std::filesystem::is_regular_file ( path, ec ) )
        return false;
    std::ifstream in ( path, std::ios::binary );
    if ( !in )
        return false;
    bool        has_exec_tray       = false;
    bool        explicitly_disabled = false;
    std::string line;
    while ( std::getline ( in, line ) )
    {
        if ( !line.empty () && line.back () == '\r' )
            line.pop_back ();
        if ( line == "Hidden=true" || line == "X-GNOME-Autostart-enabled=false" )
        {
            explicitly_disabled = true;
        }
        if ( line.starts_with ( "Exec=" ) && line.find ( "logi-options-open" ) != std::string::npos
             && line.find ( "--tray" ) != std::string::npos )
        {
            has_exec_tray = true;
        }
    }
    return has_exec_tray && !explicitly_disabled;
}

inline bool set_enabled (
    bool                         enable,
    const std::filesystem::path& config_home         = default_config_home (),
    std::string_view             executable_override = {}
)
{
    const auto      path = desktop_entry_path ( config_home );
    std::error_code ec;
    if ( !enable )
    {
        std::filesystem::remove ( path, ec );
        return !std::filesystem::exists ( path, ec );
    }
    if ( std::filesystem::is_symlink ( path, ec ) )
        return false;
    std::filesystem::create_directories ( path.parent_path (), ec );
    if ( ec )
        return false;

    const std::string exe =
        executable_override.empty () ? resolve_gui_executable () : std::string ( executable_override );
    const std::string content = "[Desktop Entry]\n"
                                "Type=Application\n"
                                "Version=1.0\n"
                                "Name=logi-option-open\n"
                                "Comment=Open-source HID++ mouse configuration tool\n"
                                "Exec="
                              + quote_exec_arg ( exe )
                              + " --tray\n"
                                "Icon=logi-options-open\n"
                                "Terminal=false\n"
                                "Categories=Utility;HardwareSettings;\n"
                                "X-GNOME-Autostart-enabled=true\n";

    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out ( tmp, std::ios::binary | std::ios::trunc );
        out.write ( content.data (), static_cast<std::streamsize> ( content.size () ) );
        if ( !out )
            return false;
    }
    std::filesystem::rename ( tmp, path, ec );
    if ( ec )
    {
        std::filesystem::remove ( tmp, ec );
        return false;
    }
    return true;
}

} // namespace loo_linux::autostart
