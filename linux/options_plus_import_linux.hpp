#pragma once

#include "../configuration_backup.hpp"
#include "../options_plus_import_core.hpp"
#include "mapping.hpp"

#include <array>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace loo_linux::options_plus
{

struct ImportSummary
{
    options_plus_import::CoreSnapshot snapshot;
    std::optional<unsigned>           dpi;
    std::optional<unsigned>           smartshift;
    std::optional<unsigned>           ratchet;
    std::optional<unsigned>           hires;
    std::optional<unsigned>           invert;
    std::optional<unsigned>           thumb_invert;
    std::filesystem::path             target;
    std::string                       backup_text;

    bool has_any_setting () const
    {
        return dpi || smartshift || ratchet || hires || invert || thumb_invert || snapshot.high_res_dpi
            || snapshot.scroll_smooth || snapshot.thumb_smooth || snapshot.battery_notify;
    }

    std::string to_json () const
    {
        auto opt_num = [] ( const std::optional<unsigned>& v ) -> std::string
        {
            return v ? std::to_string ( *v ) : "null";
        };
        auto opt_bool = [] ( const std::optional<bool>& v ) -> std::string
        {
            return v ? ( *v ? "true" : "false" ) : "null";
        };
        auto esc = [] ( std::string_view s )
        {
            std::string out = "\"";
            for ( unsigned char c : s )
            {
                if ( c == '"' || c == '\\' )
                {
                    out.push_back ( '\\' );
                    out.push_back ( static_cast<char> ( c ) );
                }
                else if ( c >= 32 )
                    out.push_back ( static_cast<char> ( c ) );
            }
            out.push_back ( '"' );
            return out;
        };
        std::ostringstream out;
        out << "{\"imported\":true,\"profiles\":" << snapshot.profile_count << ",\"macros\":" << snapshot.macro_count
            << ",\"target\":" << esc ( target.string () ) << ",\"dpi\":" << opt_num ( dpi )
            << ",\"high_res_sensor\":" << opt_bool ( snapshot.high_res_dpi )
            << ",\"smartshift\":" << opt_num ( smartshift ) << ",\"ratchet\":" << opt_num ( ratchet )
            << ",\"hires\":" << opt_num ( hires ) << ",\"scroll_smooth\":" << opt_bool ( snapshot.scroll_smooth )
            << ",\"invert\":" << opt_num ( invert ) << ",\"thumb_invert\":" << opt_num ( thumb_invert )
            << ",\"thumb_smooth\":" << opt_bool ( snapshot.thumb_smooth )
            << ",\"battery_notify\":" << opt_bool ( snapshot.battery_notify ) << '}';
        return out.str ();
    }
};

namespace detail
{

inline std::string read_sqlite_settings_json ( const std::filesystem::path& db_path )
{
    void* lib = dlopen ( "libsqlite3.so.0", RTLD_LAZY );
    if ( !lib )
        lib = dlopen ( "libsqlite3.so", RTLD_LAZY );
    if ( !lib )
        throw std::runtime_error ( "libsqlite3.so.0 is unavailable to read settings.db" );

    struct Guard
    {
        void* handle;
        ~Guard ()
        {
            if ( handle )
                dlclose ( handle );
        }
    } guard{ lib };

    struct sqlite3;
    struct sqlite3_stmt;
    using OpenV2Fn      = int ( * ) ( const char*, sqlite3**, int, const char* );
    using CloseV2Fn     = int ( * ) ( sqlite3* );
    using PrepareV2Fn   = int ( * ) ( sqlite3*, const char*, int, sqlite3_stmt**, const char** );
    using StepFn        = int ( * ) ( sqlite3_stmt* );
    using ColumnBlobFn  = const void* ( * ) ( sqlite3_stmt*, int );
    using ColumnBytesFn = int ( * ) ( sqlite3_stmt*, int );
    using FinalizeFn    = int ( * ) ( sqlite3_stmt* );

    auto open_v2     = reinterpret_cast<OpenV2Fn> ( dlsym ( lib, "sqlite3_open_v2" ) );
    auto close_v2    = reinterpret_cast<CloseV2Fn> ( dlsym ( lib, "sqlite3_close_v2" ) );
    auto prepare_v2  = reinterpret_cast<PrepareV2Fn> ( dlsym ( lib, "sqlite3_prepare_v2" ) );
    auto step_fn     = reinterpret_cast<StepFn> ( dlsym ( lib, "sqlite3_step" ) );
    auto col_blob    = reinterpret_cast<ColumnBlobFn> ( dlsym ( lib, "sqlite3_column_blob" ) );
    auto col_bytes   = reinterpret_cast<ColumnBytesFn> ( dlsym ( lib, "sqlite3_column_bytes" ) );
    auto finalize_fn = reinterpret_cast<FinalizeFn> ( dlsym ( lib, "sqlite3_finalize" ) );
    if ( !open_v2 || !close_v2 || !prepare_v2 || !step_fn || !col_blob || !col_bytes || !finalize_fn )
        throw std::runtime_error ( "libsqlite3 symbols are incomplete" );

    sqlite3*      db                   = nullptr;
    constexpr int SQLITE_OPEN_READONLY = 1;
    constexpr int SQLITE_ROW           = 100;
    if ( open_v2 ( db_path.c_str (), &db, SQLITE_OPEN_READONLY, nullptr ) != 0 || !db )
    {
        if ( db )
            close_v2 ( db );
        throw std::runtime_error ( "Cannot open Options+ settings.db read-only" );
    }

    sqlite3_stmt* stmt = nullptr;
    std::string   json;
    if ( prepare_v2 ( db, "SELECT file FROM data ORDER BY _id DESC LIMIT 1", -1, &stmt, nullptr ) == 0 && stmt )
    {
        if ( step_fn ( stmt ) == SQLITE_ROW )
        {
            const void* ptr = col_blob ( stmt, 0 );
            const int   len = col_bytes ( stmt, 0 );
            if ( ptr && len > 0 && static_cast<std::size_t> ( len ) <= 64u * 1024u * 1024u )
                json.assign ( static_cast<const char*> ( ptr ), static_cast<std::size_t> ( len ) );
        }
        finalize_fn ( stmt );
    }
    close_v2 ( db );
    if ( json.empty () )
        throw std::runtime_error ( "No settings record found in Options+ settings.db" );
    return json;
}

inline std::string strip_options_plus_comments ( std::string_view text )
{
    std::string out;
    out.reserve ( text.size () );
    while ( !text.empty () )
    {
        const auto nl       = text.find ( '\n' );
        const auto line     = text.substr ( 0, nl );
        const auto stripped = trim ( line );
        if ( !stripped.starts_with ( "# options-plus." ) )
        {
            out.append ( line );
            if ( nl != std::string_view::npos )
                out.push_back ( '\n' );
        }
        text = ( nl == std::string_view::npos ) ? std::string_view{} : text.substr ( nl + 1 );
    }
    return out;
}

inline std::string default_mappings_text ()
{
    return "# Experimental Linux mappings.\n"
           "[global]\n"
           "0052=MouseMiddle\n"
           "0053=MouseBack\n"
           "0056=MouseForward\n"
           "00C4=WheelMode\n"
           "00C3=Super+Tab\n"
           "00C3.left=Ctrl+Alt+Left\n"
           "00C3.right=Ctrl+Alt+Right\n"
           "00C3.up=Super\n"
           "00C3.down=Super+D\n"
           "thumb.left=VolumeDown\n"
           "thumb.right=VolumeUp\n"
           "thumb.speed=100\n";
}

} // namespace detail

inline options_plus_import::CoreSnapshot load_source ( const std::filesystem::path& source )
{
    if ( !std::filesystem::is_regular_file ( source ) )
        throw std::runtime_error ( "Options+ source file not found: " + source.string () );

    std::ifstream in ( source, std::ios::binary );
    if ( !in )
        throw std::runtime_error ( "Cannot open Options+ source: " + source.string () );

    std::array<char, 16> magic{};
    in.read ( magic.data (), static_cast<std::streamsize> ( magic.size () ) );
    const auto read_n = static_cast<std::size_t> ( in.gcount () );

    std::string           json;
    static constexpr char sqlite_magic[ 16 ] =
        { 'S', 'Q', 'L', 'i', 't', 'e', ' ', 'f', 'o', 'r', 'm', 'a', 't', ' ', '3', '\0' };
    if ( read_n == 16 && std::memcmp ( magic.data (), sqlite_magic, 16 ) == 0 )
    {
        in.close ();
        json = detail::read_sqlite_settings_json ( source );
    }
    else
    {
        in.seekg ( 0, std::ios::end );
        const auto total = static_cast<std::size_t> ( in.tellg () );
        if ( total == 0 || total > 64u * 1024u * 1024u )
            throw std::runtime_error ( "Options+ JSON file is empty or too large" );
        in.seekg ( 0, std::ios::beg );
        json.resize ( total );
        in.read ( json.data (), static_cast<std::streamsize> ( total ) );
    }

    auto snap = options_plus_import::parse_settings_json_core ( json );
    if ( !snap.found )
        throw std::runtime_error ( "Invalid Options+ settings payload" );
    return snap;
}

inline ImportSummary build_import_into_mappings (
    const options_plus_import::CoreSnapshot& snap,
    std::string_view                         existing_mappings,
    const std::filesystem::path&             target_path
)
{
    ImportSummary summary;
    summary.snapshot = snap;
    summary.target   = target_path;

    const auto decoded = loo_backup::decode (
        existing_mappings.empty () ? std::string_view ( detail::default_mappings_text () ) : existing_mappings
    );
    loo_backup::Configuration config;
    config.settings = decoded.settings;

    if ( snap.pointer_value )
    {
        summary.dpi =
            options_plus_import::dpi_from_options_plus ( *snap.pointer_value, snap.high_res_dpi.value_or ( true ) );
        config.settings[ 0 ] = summary.dpi;
    }
    if ( snap.smartshift_enabled )
    {
        summary.smartshift =
            *snap.smartshift_enabled
                ? options_plus_import::smartshift_threshold_from_percent ( snap.smartshift_sensitivity.value_or ( 80 ) )
                : 0u;
        config.settings[ 1 ] = summary.smartshift;
    }
    if ( snap.smartshift_ratchet )
    {
        summary.ratchet      = *snap.smartshift_ratchet ? 1u : 0u;
        config.settings[ 2 ] = summary.ratchet;
    }
    if ( snap.scroll_smooth )
    {
        summary.hires        = *snap.scroll_smooth ? 1u : 0u;
        config.settings[ 3 ] = summary.hires;
    }
    if ( snap.scroll_inverted )
    {
        summary.invert       = *snap.scroll_inverted ? 1u : 0u;
        config.settings[ 4 ] = summary.invert;
    }
    if ( snap.thumb_inverted )
    {
        summary.thumb_invert = *snap.thumb_inverted ? 1u : 0u;
        config.settings[ 5 ] = summary.thumb_invert;
    }

    if ( !summary.has_any_setting () )
        throw std::runtime_error ( "No importable DPI, SmartShift, or wheel preferences found in Options+ file" );

    std::string meta_comments;
    if ( snap.high_res_dpi )
        meta_comments += std::string ( "# options-plus.high_res_dpi=" ) + ( *snap.high_res_dpi ? "1\n" : "0\n" );
    if ( snap.scroll_smooth )
        meta_comments += std::string ( "# options-plus.scroll_smooth=" ) + ( *snap.scroll_smooth ? "1\n" : "0\n" );
    if ( snap.thumb_smooth )
        meta_comments += std::string ( "# options-plus.thumb_smooth=" ) + ( *snap.thumb_smooth ? "1\n" : "0\n" );
    if ( snap.battery_notify )
        meta_comments += std::string ( "# options-plus.battery_notify=" ) + ( *snap.battery_notify ? "1\n" : "0\n" );

    const std::string clean_body = detail::strip_options_plus_comments ( decoded.mappings );
    config.mappings              = meta_comments + clean_body;
    summary.backup_text          = loo_backup::encode ( config );

    // Validate before touching disk.
    static_cast<void> ( parse ( summary.backup_text ) );
    return summary;
}

inline ImportSummary import_file_to_mappings (
    const std::filesystem::path& source,
    const std::filesystem::path& target,
    const std::filesystem::path& fallback_defaults = {}
)
{
    if ( std::filesystem::is_symlink ( target ) )
        throw std::runtime_error ( "Target mappings path cannot be a symbolic link" );
    std::error_code ec;
    if ( std::filesystem::exists ( target, ec ) && std::filesystem::equivalent ( source, target, ec ) )
        throw std::runtime_error ( "Source and target paths must be different" );

    const auto  snap = load_source ( source );
    std::string existing;
    if ( std::filesystem::exists ( target ) )
    {
        std::ifstream in ( target, std::ios::binary );
        if ( !in )
            throw std::runtime_error ( "Cannot read existing mappings: " + target.string () );
        existing.assign ( ( std::istreambuf_iterator<char> ( in ) ), {} );
    }
    else if ( !fallback_defaults.empty () && std::filesystem::exists ( fallback_defaults ) )
    {
        std::ifstream in ( fallback_defaults, std::ios::binary );
        if ( in )
            existing.assign ( ( std::istreambuf_iterator<char> ( in ) ), {} );
    }

    auto summary = build_import_into_mappings ( snap, existing, target );

    if ( target.has_parent_path () )
        std::filesystem::create_directories ( target.parent_path () );
    auto tmp = target;
    tmp += ".import-tmp";
    {
        std::ofstream out ( tmp, std::ios::binary | std::ios::trunc );
        out.write ( summary.backup_text.data (), static_cast<std::streamsize> ( summary.backup_text.size () ) );
        if ( !out )
            throw std::runtime_error ( "Cannot write temporary mappings file" );
    }
    std::filesystem::rename ( tmp, target );
    return summary;
}

} // namespace loo_linux::options_plus
