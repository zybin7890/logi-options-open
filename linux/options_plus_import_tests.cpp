#include "options_plus_import_linux.hpp"

#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
void require ( bool ok, const char* msg )
{
    if ( !ok )
        throw std::runtime_error ( msg );
}

void create_sample_settings_db (
    const std::filesystem::path& db_path,
    const std::string&           old_json,
    const std::string&           latest_json
)
{
    void* lib = dlopen ( "libsqlite3.so.0", RTLD_LAZY );
    if ( !lib )
        lib = dlopen ( "libsqlite3.so", RTLD_LAZY );
    require ( lib != nullptr, "Cannot load libsqlite3.so.0 for test fixture" );
    struct Cleanup
    {
        void* lib;
        ~Cleanup ()
        {
            dlclose ( lib );
        }
    } guard{ lib };

    struct sqlite3;
    using OpenFn  = int ( * ) ( const char*, sqlite3**, int, const char* );
    using ExecFn  = int ( * ) ( sqlite3*, const char*, int ( * ) ( void*, int, char**, char** ), void*, char** );
    using CloseFn = int ( * ) ( sqlite3* );
    auto open_v2  = reinterpret_cast<OpenFn> ( dlsym ( lib, "sqlite3_open_v2" ) );
    auto exec_fn  = reinterpret_cast<ExecFn> ( dlsym ( lib, "sqlite3_exec" ) );
    auto close_v2 = reinterpret_cast<CloseFn> ( dlsym ( lib, "sqlite3_close_v2" ) );
    require ( open_v2 && exec_fn && close_v2, "Missing sqlite3 symbols" );

    sqlite3* db = nullptr;
    require (
        open_v2 ( db_path.c_str (), &db, 6 /* READWRITE | CREATE */, nullptr ) == 0 && db,
        "Failed to create fixture settings.db"
    );

    auto escape_sql = [] ( const std::string& s )
    {
        std::string out;
        for ( char c : s )
        {
            if ( c == '\'' )
                out += "''";
            else
                out.push_back ( c );
        }
        return out;
    };

    const std::string sql    = "CREATE TABLE data (_id INTEGER PRIMARY KEY, file BLOB);"
                               "INSERT INTO data (_id, file) VALUES (1, '"
                             + escape_sql ( old_json )
                             + "');"
                               "INSERT INTO data (_id, file) VALUES (2, '"
                             + escape_sql ( latest_json ) + "');";
    char*             errmsg = nullptr;
    const int         rc     = exec_fn ( db, sql.c_str (), nullptr, nullptr, &errmsg );
    if ( errmsg )
        std::cerr << "sqlite3_exec: " << errmsg << '\n';
    close_v2 ( db );
    require ( rc == 0, "Failed to populate fixture settings.db" );
}
} // namespace

int main ()
{
    namespace fs         = std::filesystem;
    const fs::path  temp = fs::temp_directory_path () / "logi-op-import-test";
    std::error_code ec;
    fs::remove_all ( temp, ec );
    fs::create_directories ( temp, ec );
    struct TempGuard
    {
        fs::path p;
        ~TempGuard ()
        {
            std::error_code e;
            fs::remove_all ( p, e );
        }
    } temp_guard{ temp };

    try
    {
        constexpr const char* sample_json =
            "{\"use_system_theme\":true,\"battery_notify\":{\"level\":\"CRITICAL\"},"
            "\"profile-default\":{\"id\":\"default\"},\"profile-chrome\":{\"id\":\"chrome\"},"
            "\"pointerSpeed\":{\"active\":{\"dpiLevel\":1,\"highResolutionSensorActive\":true,\"value\":0.66}},"
            "\"mouseScrollWheelSettings\":{\"dir\":\"INVERTED\",\"isSmooth\":true,"
            "\"smartshift\":{\"isEnabled\":true,\"mode\":\"RATCHET\",\"sensitivity\":83}},"
            "\"mouseThumbWheelSettings\":{\"dir\":\"STANDARD\",\"isSmooth\":false}}";

        // 1. Core JSON parser & DPI/SmartShift math.
        const auto snap = options_plus_import::parse_settings_json_core ( sample_json );
        require ( snap.found && snap.profile_count == 2, "Profile count mismatch" );
        require ( snap.high_res_dpi && *snap.high_res_dpi, "High-res DPI flag mismatch" );
        require (
            options_plus_import::dpi_from_options_plus ( *snap.pointer_value, true ) == 5350,
            "High-res DPI calculation mismatch"
        );
        require (
            options_plus_import::dpi_from_options_plus ( 0.5, false ) == 2100,
            "Standard 4000-max DPI calculation mismatch"
        );
        require (
            options_plus_import::smartshift_threshold_from_percent ( 25 ) == 38,
            "SmartShift 25% rounding boundary mismatch"
        );
        require (
            options_plus_import::smartshift_threshold_from_percent ( 75 ) == 15,
            "SmartShift 75% rounding boundary mismatch"
        );

        // 2. JSON import into existing mappings.ini preserves mappings and validates.
        const fs::path json_path = temp / "settings.json";
        {
            std::ofstream out ( json_path );
            out << sample_json;
        }
        const fs::path mappings_path = temp / "mappings.ini";
        {
            std::ofstream out ( mappings_path );
            out << "[global]\n0053=MouseBack\nthumb.left=VolumeDown\n[firefox]\n0053=Ctrl+Tab\n";
        }
        const auto res1 = loo_linux::options_plus::import_file_to_mappings ( json_path, mappings_path );
        require (
            res1.dpi == 5350 && res1.smartshift == 12 && res1.ratchet == 1 && res1.hires == 1 && res1.invert == 1
                && res1.thumb_invert == 0,
            "JSON import summary settings mismatch"
        );

        std::string written;
        {
            std::ifstream in ( mappings_path, std::ios::binary );
            written.assign ( ( std::istreambuf_iterator<char> ( in ) ), {} );
        }
        const auto decoded = loo_backup::decode ( written );
        require (
            decoded.settings[ 0 ] == 5350 && decoded.settings[ 1 ] == 12 && decoded.settings[ 2 ] == 1
                && decoded.settings[ 3 ] == 1 && decoded.settings[ 4 ] == 1 && decoded.settings[ 5 ] == 0,
            "Backup header settings in mappings.ini mismatch"
        );
        require (
            decoded.mappings.find ( "# options-plus.high_res_dpi=1" ) != std::string::npos
                && decoded.mappings.find ( "# options-plus.scroll_smooth=1" ) != std::string::npos
                && decoded.mappings.find ( "# options-plus.thumb_smooth=0" ) != std::string::npos,
            "Options+ comment metadata missing"
        );
        const auto parsed_cfg = loo_linux::parse ( written );
        require ( parsed_cfg.profiles.contains ( "firefox" ), "Existing profile lost after import" );

        // 3. Real SQLite3 settings.db import picks latest row (_id=2) read-only.
        const fs::path db_path = temp / "settings.db";
        create_sample_settings_db (
            db_path,
            "{\"pointerSpeed\":{\"value\":0.0}}",
            "{\"pointerSpeed\":{\"highResolutionSensorActive\":false,\"value\":0.5},"
            "\"mouseScrollWheelSettings\":{\"dir\":\"STANDARD\",\"isSmooth\":false,"
            "\"smartshift\":{\"isEnabled\":false,\"mode\":\"FREESPIN\",\"sensitivity\":50}},"
            "\"mouseThumbWheelSettings\":{\"dir\":\"INVERTED\",\"isSmooth\":true}}"
        );
        const auto res2 = loo_linux::options_plus::import_file_to_mappings ( db_path, mappings_path );
        require (
            res2.dpi == 2100 && res2.smartshift == 0 && res2.ratchet == 0 && res2.hires == 0 && res2.invert == 0
                && res2.thumb_invert == 1,
            "SQLite settings.db latest-row import mismatch"
        );

        // 4. Macro JSON summary import/export round-trip & decoy key safety.
        constexpr const char* macro_payload =
            "{\"note\":\"\\\"pointerSpeed\\\":{\\\"value\\\":0.99}\","
            "\"macro_infos\":[{\"id\":\"m_demo\",\"name\":\"\\u6d4b\\u8bd5\","
            "\"description\":\"Test\",\"categories\":[\"AI\"],\"cards\":["
            "{\"attribute\":\"MACRO_PLAYBACK\",\"macro\":{\"type\":\"DELAY\",\"delay\":{\"durationMs\":250}}},"
            "{\"attribute\":\"MACRO_PLAYBACK\",\"macro\":{\"type\":\"TEXT_BLOCK\",\"textBlock\":{\"text\":"
            "\"hi\\nthere\"}}}]}],"
            "\"pointerSpeed\":{\"value\":0.5}}";
        const auto macro_snap = options_plus_import::parse_settings_json_core ( macro_payload );
        require (
            macro_snap.macro_count == 1 && macro_snap.pointer_value && *macro_snap.pointer_value > 0.49
                && *macro_snap.pointer_value < 0.51,
            "Macro count or decoy-safe pointerSpeed parsing failed"
        );
        const auto doc = options_plus_import::parse_macro_json_summary ( macro_payload );
        require (
            doc.valid () && doc.id == "m_demo" && doc.name == "测试" && doc.cards.size () == 2
                && doc.cards[ 0 ].type == "DELAY" && doc.cards[ 0 ].detail == "250"
                && doc.cards[ 1 ].type == "TEXT_BLOCK" && doc.cards[ 1 ].detail == "hi\nthere",
            "Macro JSON parse mismatch"
        );
        const auto rt =
            options_plus_import::parse_macro_json_summary ( options_plus_import::export_macro_json_document ( doc ) );
        require (
            rt.valid () && rt.id == "m_demo" && rt.cards.size () == 2 && rt.cards[ 1 ].detail == "hi\nthere",
            "Macro JSON export round-trip mismatch"
        );

        std::cout << "PASS: Options+ JSON, macro JSON, & SQLite settings.db import into validated mappings.ini.\n";
        return 0;
    }
    catch ( const std::exception& e )
    {
        std::cerr << e.what () << '\n';
        return 1;
    }
}
