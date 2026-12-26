#pragma once

#include "../options_plus_import_core.hpp"

#include <filesystem>
#include <windows.h>

namespace options_plus_import
{

struct Snapshot
{
    bool                    found{};
    std::size_t             db_bytes{};
    unsigned                profile_count{};
    unsigned                macro_count{};
    std::optional<bool>     use_system_theme;
    std::optional<bool>     battery_notify;
    std::optional<bool>     high_res_dpi;
    std::optional<double>   pointer_value;
    std::optional<bool>     scroll_inverted;
    std::optional<bool>     scroll_smooth;
    std::optional<bool>     smartshift_enabled;
    std::optional<bool>     smartshift_ratchet;
    std::optional<unsigned> smartshift_sensitivity;
    std::optional<bool>     thumb_inverted;
    std::optional<bool>     thumb_smooth;
    std::wstring            error;
};

inline Snapshot parse_settings_json ( std::string_view json )
{
    const CoreSnapshot core = parse_settings_json_core ( json );
    Snapshot           snap;
    snap.found                  = core.found;
    snap.db_bytes               = core.db_bytes;
    snap.profile_count          = core.profile_count;
    snap.macro_count            = core.macro_count;
    snap.use_system_theme       = core.use_system_theme;
    snap.battery_notify         = core.battery_notify;
    snap.high_res_dpi           = core.high_res_dpi;
    snap.pointer_value          = core.pointer_value;
    snap.scroll_inverted        = core.scroll_inverted;
    snap.scroll_smooth          = core.scroll_smooth;
    snap.smartshift_enabled     = core.smartshift_enabled;
    snap.smartshift_ratchet     = core.smartshift_ratchet;
    snap.smartshift_sensitivity = core.smartshift_sensitivity;
    snap.thumb_inverted         = core.thumb_inverted;
    snap.thumb_smooth           = core.thumb_smooth;
    return snap;
}

inline std::filesystem::path default_db_path ()
{
    wchar_t     buf[ MAX_PATH ]{};
    const DWORD n = GetEnvironmentVariableW ( L"LOCALAPPDATA", buf, MAX_PATH );
    if ( !n || n >= MAX_PATH )
        return {};
    return std::filesystem::path ( std::wstring_view ( buf, n ) ) / L"LogiOptionsPlus" / L"settings.db";
}

inline Snapshot load_from_db ( const std::filesystem::path& db_path = default_db_path () )
{
    Snapshot out;
    if ( db_path.empty () || !std::filesystem::exists ( db_path ) )
    {
        out.error = L"未找到原版 Logi Options+ 数据库 (settings.db)。";
        return out;
    }

    HMODULE sqlite = LoadLibraryW ( L"winsqlite3.dll" );
    if ( !sqlite )
    {
        out.error = L"系统缺少 winsqlite3.dll，无法读取 settings.db。";
        return out;
    }

    struct sqlite3;
    struct sqlite3_stmt;
    using OpenV2Fn      = int ( __stdcall* ) ( const char*, sqlite3**, int, const char* );
    using CloseV2Fn     = int ( __stdcall* ) ( sqlite3* );
    using PrepareV2Fn   = int ( __stdcall* ) ( sqlite3*, const char*, int, sqlite3_stmt**, const char** );
    using StepFn        = int ( __stdcall* ) ( sqlite3_stmt* );
    using ColumnBlobFn  = const void*(__stdcall*) ( sqlite3_stmt*, int );
    using ColumnBytesFn = int ( __stdcall* ) ( sqlite3_stmt*, int );
    using FinalizeFn    = int ( __stdcall* ) ( sqlite3_stmt* );

    auto open_v2 =
        reinterpret_cast<OpenV2Fn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_open_v2" ) ) );
    auto close_v2 =
        reinterpret_cast<CloseV2Fn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_close_v2" ) ) );
    auto prepare_v2 =
        reinterpret_cast<PrepareV2Fn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_prepare_v2" ) ) );
    auto step_fn = reinterpret_cast<StepFn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_step" ) ) );
    auto col_blob =
        reinterpret_cast<ColumnBlobFn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_column_blob" ) ) );
    auto col_bytes = reinterpret_cast<ColumnBytesFn> (
        reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_column_bytes" ) )
    );
    auto finalize_fn =
        reinterpret_cast<FinalizeFn> ( reinterpret_cast<void*> ( GetProcAddress ( sqlite, "sqlite3_finalize" ) ) );

    if ( !open_v2 || !close_v2 || !prepare_v2 || !step_fn || !col_blob || !col_bytes || !finalize_fn )
    {
        FreeLibrary ( sqlite );
        out.error = L"winsqlite3.dll 导出符号不完整。";
        return out;
    }

    const auto  u8_wide = db_path.wstring ();
    const int   n       = WideCharToMultiByte ( CP_UTF8, 0, u8_wide.c_str (), -1, nullptr, 0, nullptr, nullptr );
    std::string u8_path ( n > 0 ? static_cast<std::size_t> ( n - 1 ) : 0, '\0' );
    if ( n > 1 )
        WideCharToMultiByte ( CP_UTF8, 0, u8_wide.c_str (), -1, u8_path.data (), n, nullptr, nullptr );

    sqlite3*      db                   = nullptr;
    constexpr int SQLITE_OPEN_READONLY = 1;
    constexpr int SQLITE_ROW           = 100;
    if ( open_v2 ( u8_path.c_str (), &db, SQLITE_OPEN_READONLY, nullptr ) != 0 || !db )
    {
        if ( db )
            close_v2 ( db );
        FreeLibrary ( sqlite );
        out.error = L"无法以只读方式打开 settings.db（可能被锁定）。";
        return out;
    }

    sqlite3_stmt* stmt = nullptr;
    std::string   json;
    if ( prepare_v2 ( db, "SELECT file FROM data ORDER BY _id DESC LIMIT 1", -1, &stmt, nullptr ) == 0 && stmt )
    {
        if ( step_fn ( stmt ) == SQLITE_ROW )
        {
            const void* ptr = col_blob ( stmt, 0 );
            const int   len = col_bytes ( stmt, 0 );
            if ( ptr && len > 0 )
                json.assign ( static_cast<const char*> ( ptr ), static_cast<std::size_t> ( len ) );
        }
        finalize_fn ( stmt );
    }
    close_v2 ( db );
    FreeLibrary ( sqlite );

    if ( json.empty () )
    {
        out.error = L"settings.db 中未找到有效的配置记录。";
        return out;
    }
    return parse_settings_json ( json );
}

} // namespace options_plus_import
