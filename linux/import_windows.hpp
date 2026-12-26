#pragma once
#include "mapping.hpp"

namespace loo_linux
{
// Only translate complete Windows bindings. Never rewrite text inside a macro.
inline std::string import_windows ( std::string_view ini, std::string_view editor = {} )
{
    std::string           result;
    std::set<std::string> sections;
    while ( !ini.empty () )
    {
        const auto end  = ini.find ( '\n' );
        const auto raw  = ini.substr ( 0, end );
        auto       line = trim ( raw );
        ini             = end == ini.npos ? std::string_view{} : ini.substr ( end + 1 );
        if ( line.starts_with ( '[' ) && line.ends_with ( ']' ) )
        {
            const auto section = line.substr ( 1, line.size () - 2 );
            auto       name    = normalized ( section );
            if ( name.ends_with ( ".exe" ) && !name.starts_with ( "ring/" ) )
            {
                name = name.substr ( name.find_last_of ( "/\\" ) + 1 );
                name.resize ( name.size () - 4 );
                if ( name == "chrome" )
                    name = "google-chrome";
                if ( name.empty () || name == "global" || name == "hotkeys" || name == "ring" )
                    throw std::runtime_error ( "Invalid Windows profile name" );
                result += "[" + name + "]\n";
            }
            else
                result += std::string ( raw ) + "\n";
            if ( !name.starts_with ( "ring/" ) && !sections.insert ( name ).second )
                throw std::runtime_error ( "Overlapping application profiles after conversion" );
            continue;
        }
        auto split = line.find ( '=' );
        if ( split == line.npos || line.starts_with ( '#' ) || line.starts_with ( ';' ) )
        {
            result += std::string ( raw ) + "\n";
            continue;
        }
        const auto key = trim ( line.substr ( 0, split ) ), value = trim ( line.substr ( split + 1 ) );
        if ( key == "scroll.smooth" || key == "scroll.smooth.all" || key == "thumb.smooth" )
        {
            result += "# Windows only: " + std::string ( line ) + "\n";
            continue;
        }
        std::string mapped ( value );
        if ( value == "Win+Ctrl+Left" )
            mapped = "Ctrl+Alt+Left";
        else if ( value == "Win+Ctrl+Right" )
            mapped = "Ctrl+Alt+Right";
        else if ( value == "Win+Shift+S" )
            mapped = "PrintScreen";
        else if ( value == "Open(notepad.exe)" )
        {
            if ( editor.empty () )
            {
                result += "# Windows only: " + std::string ( line ) + "\n";
                continue;
            }
            mapped = "Launch(" + std::string ( editor ) + ")";
        }
        else if ( value.starts_with ( "Win+" ) && value.find_first_of ( "();" ) == value.npos )
            mapped = "Super+" + std::string ( value.substr ( 4 ) );
        else if ( value == "Win" )
            mapped = "Super";
        result += std::string ( key ) + " = " + mapped + "\n";
    }
    return result;
}
} // namespace loo_linux
