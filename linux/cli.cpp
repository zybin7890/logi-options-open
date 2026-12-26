#include "../configuration_backup.hpp"
#include "agent.hpp"
#include "autostart_linux.hpp"
#include "config_sync_linux.hpp"
#include "desktop.hpp"
#include "first_run.hpp"
#include "options_plus_import_linux.hpp"
#include "pairing_linux.hpp"
#include "ui_prefs.hpp"

#include <iostream>
#include <sstream>
#include <thread>

namespace
{
bool consent ()
{
    if ( !loo::notice_required () )
        return true;
    std::cerr << loo::notice_text << "\n\nRead the notice, then run: logi-cli accept-disclaimer\n";
    return false;
}

std::filesystem::path default_linux_ini_near_exe ()
{
    std::error_code ec;
    const auto      bin = std::filesystem::canonical ( "/proc/self/exe", ec ).parent_path ();
    for ( const auto& candidate : { bin / "default-linux.ini", bin / "../share/logi-options-open/default-linux.ini" } )
    {
        if ( std::filesystem::is_regular_file ( candidate, ec ) )
            return candidate;
    }
    return {};
}

void help ()
{
    std::cout << "logi-option-open - experimental Linux backend\n"
                 "logi-cli disclaimer | accept-disclaimer | check-disclaimer\n"
                 "logi-cli --help | --version\n"
                 "logi-cli list | status | status-json | hosts | hosts-json | agent-status | desktop-status\n"
                 "logi-cli pairing-status | pairing-json | bluetooth-pair | bolt-pair-open [secs] | bolt-pair-close\n"
                 "logi-cli autostart [status|on|off] | log-level [off|error|info|debug]\n"
                 "logi-cli cloud-sync <status|configure|sync|drive-auth|drive-disconnect> [options]\n"
                 "logi-cli set <dpi|smartshift|ratchet|hires|invert|thumb-invert> <value>\n"
                 "logi-cli switch-host <1..3> | recover-input\n"
                 "logi-cli check-config [file] | run [file] | reload [file] | stop\n"
                 "logi-cli import-options-plus <settings.db|settings.json> [target-mappings.ini]\n"
                 "logi-cli check-actions FILE | play-actions FILE | preview-ring CONFIG\n"
                 "Action FILE: one [hotkeys] entry, matching the Windows/API format.\n"
                 "Running daemon exclusively owns HID; commands use acknowledged local IPC.\n"
                 "run supervises the mapping worker. Use stop, recover-input or Ctrl+C to exit.\n"
                 "play-actions accepted=true means queued, not completed. Inspect agent-status\n"
                 "pending_actions, last_completed_action and last_action_error for execution.\n"
                 "reload succeeds only after device/configuration application.\n"
                 "Desktop features use X11 or the native GNOME/KDE Wayland bridge. Check\n"
                 "desktop-status for live capabilities; basic uinput mappings are independent.\n"
                 "Flow LAN discovery & clipboard sync are available in the GUI.\n"
                 "Firmware updates are unsupported.\n";
}

void populate_hosts_from_ipc ( loo_linux::pairing::PairingSnapshot& snap )
{
    try
    {
        const auto hosts_json = loo_linux::transact ( "hosts-json" );
        // Parse minimal JSON array [{"slot":1,"current":true,"paired":true},...]
        std::size_t pos = 0;
        while ( ( pos = hosts_json.find ( '{', pos ) ) != std::string::npos )
        {
            const auto end = hosts_json.find ( '}', pos );
            if ( end == std::string::npos )
                break;
            const auto                       obj = std::string_view ( hosts_json ).substr ( pos, end - pos + 1 );
            loo_linux::pairing::HostSlotInfo slot{};
            if ( const auto sp = obj.find ( "\"slot\":" ); sp != std::string_view::npos )
                slot.slot = static_cast<unsigned> ( std::atoi ( obj.data () + sp + 7 ) );
            slot.current = obj.find ( "\"current\":true" ) != std::string_view::npos;
            if ( obj.find ( "\"paired\":true" ) != std::string_view::npos )
                slot.paired = true;
            else if ( obj.find ( "\"paired\":false" ) != std::string_view::npos )
                slot.paired = false;
            if ( slot.slot >= 1 && slot.slot <= 3 )
                snap.host_slots.push_back ( slot );
            pos = end + 1;
        }
    }
    catch ( ... )
    {
    }
    try
    {
        const auto st = loo_linux::transact ( "status-json" );
        if ( const auto key = st.find ( "\"device\":\"" ); key != std::string::npos )
        {
            const auto start = key + 10;
            const auto end   = st.find ( '"', start );
            if ( end != std::string::npos )
                snap.device_name = st.substr ( start, end - start );
        }
    }
    catch ( ... )
    {
    }
}
} // namespace

int main ( int argc, char** argv )
{
    try
    {
        const std::string command = argc > 1 ? argv[ 1 ] : "help";
        if ( command == "help" || command == "--help" || command == "-h" )
        {
            help ();
            return 0;
        }
        if ( command == "--version" || command == "-v" )
        {
            std::cout << "logi-cli " LOGI_OPEN_VERSION " (Linux)\n";
            return 0;
        }
        if ( command == "desktop-status" )
        {
            if ( argc != 2 )
                throw std::runtime_error ( "desktop-status takes no arguments" );
            loo_linux::Desktop desktop;
            std::cout << desktop.status_json () << '\n';
            return 0;
        }
        if ( command == "pairing-status" || command == "pairing-json" )
        {
            if ( argc != 2 )
                throw std::runtime_error ( command + " takes no arguments" );
            const bool daemon_active = loo_linux::running ();
            auto       snap          = loo_linux::pairing::collect_pairing_snapshot ( !daemon_active );
            if ( daemon_active )
                populate_hosts_from_ipc ( snap );
            std::cout << loo_linux::pairing::pairing_snapshot_json ( snap ) << '\n';
            return 0;
        }
        if ( command == "bluetooth-pair" )
        {
            if ( argc != 2 )
                throw std::runtime_error ( "bluetooth-pair takes no arguments" );
            std::string tool, err;
            if ( !loo_linux::pairing::launch_bluetooth_pairing ( tool, err ) )
                throw std::runtime_error ( err );
            std::cout << "{\"launched\":true,\"tool\":\"" << tool << "\"}\n";
            return 0;
        }
        if ( command == "bolt-pair-open" || command == "bolt-pair-close" )
        {
            if ( argc > 3 )
                throw std::runtime_error ( "Usage: logi-cli bolt-pair-open [seconds]" );
            if ( !consent () )
                return 2;
            if ( loo_linux::running () )
                throw std::runtime_error (
                    "Stop the running mouse backend before toggling Bolt receiver pairing lock"
                );
            const bool     open = ( command == "bolt-pair-open" );
            const unsigned secs = ( open && argc == 3 ) ? loo_linux::number ( argv[ 2 ] ) : 30u;
            std::string    err;
            if ( !loo_linux::pairing::set_receiver_pairing_lock ( open, secs, err ) )
                throw std::runtime_error ( err );
            std::cout << "{\"pairing_lock\":" << ( open ? "true" : "false" ) << ",\"timeout\":" << ( open ? secs : 0u )
                      << "}\n";
            return 0;
        }
        if ( command == "import-options-plus" )
        {
            if ( argc != 3 && argc != 4 )
                throw std::runtime_error (
                    "Usage: logi-cli import-options-plus <settings.db|settings.json> [target-mappings.ini]"
                );
            const auto source = std::filesystem::absolute ( argv[ 2 ] );
            const auto target = std::filesystem::absolute (
                argc == 4 ? std::filesystem::path ( argv[ 3 ] ) : loo_linux::config_path ()
            );
            const auto summary =
                loo_linux::options_plus::import_file_to_mappings ( source, target, default_linux_ini_near_exe () );
            std::cout << summary.to_json () << '\n';
            return 0;
        }
        if ( command == "autostart" )
        {
            const std::string sub = argc >= 3 ? argv[ 2 ] : "status";
            if ( argc > 3 || ( sub != "status" && sub != "on" && sub != "off" ) )
                throw std::runtime_error ( "Usage: logi-cli autostart [status|on|off]" );
            const auto entry = loo_linux::autostart::desktop_entry_path ();
            if ( sub == "on" )
            {
                if ( !loo_linux::autostart::set_enabled ( true ) )
                    throw std::runtime_error ( "Cannot enable Linux autostart entry: " + entry.string () );
            }
            else if ( sub == "off" )
            {
                if ( !loo_linux::autostart::set_enabled ( false ) )
                    throw std::runtime_error ( "Cannot disable Linux autostart entry: " + entry.string () );
            }
            const bool enabled  = loo_linux::autostart::is_enabled ();
            auto       json_esc = [] ( std::string_view v )
            {
                std::string out = "\"";
                for ( unsigned char c : v )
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
            std::cout << "{\"enabled\":" << ( enabled ? "true" : "false" )
                      << ",\"path\":" << json_esc ( entry.string () ) << "}\n";
            return 0;
        }
        if ( command == "log-level" )
        {
            if ( argc > 3 )
                throw std::runtime_error ( "Usage: logi-cli log-level [off|error|info|debug]" );
            const auto prefs_path = loo_linux::ui_prefs_path_for ( loo_linux::config_path () );
            if ( argc == 2 || std::string_view ( argv[ 2 ] ) == "status" || std::string_view ( argv[ 2 ] ) == "get" )
            {
                if ( loo_linux::running () )
                {
                    std::cout << loo_linux::transact ( "log-level" ) << '\n';
                    return 0;
                }
                const auto prefs = loo_linux::load_ui_prefs ( prefs_path );
                const auto lvl =
                    loo_linux::is_valid_log_level ( prefs.log_level ) ? prefs.log_level : std::string ( "info" );
                std::cout << "{\"log_level\":\"" << lvl << "\"}\n";
                return 0;
            }
            const std::string level ( argv[ 2 ] );
            if ( !loo_linux::is_valid_log_level ( level ) )
                throw std::runtime_error ( "Log level must be off, error, info, or debug" );
            auto prefs      = loo_linux::load_ui_prefs ( prefs_path );
            prefs.log_level = level;
            if ( !loo_linux::save_ui_prefs ( prefs_path, prefs ) )
                throw std::runtime_error ( "Cannot save log level preference" );
            if ( loo_linux::running () )
            {
                std::cout << loo_linux::transact ( "set-log-level " + level ) << '\n';
                return 0;
            }
            std::cout << "{\"log_level\":\"" << level << "\"}\n";
            return 0;
        }
        if ( command == "cloud-sync" )
        {
            if ( argc < 3 )
                throw std::runtime_error (
                    "Usage: logi-cli cloud-sync <status|configure|sync|drive-auth|drive-disconnect> [options]"
                );
            const std::string sub      = argv[ 2 ];
            auto              json_esc = [] ( std::string_view v )
            {
                std::string    out   = "\"";
                constexpr char hex[] = "0123456789abcdef";
                for ( unsigned char c : v )
                {
                    if ( c == '"' || c == '\\' )
                    {
                        out.push_back ( '\\' );
                        out.push_back ( static_cast<char> ( c ) );
                    }
                    else if ( c < 32 )
                    {
                        out += "\\u00";
                        out += hex[ c >> 4 ];
                        out += hex[ c & 15 ];
                    }
                    else
                        out.push_back ( static_cast<char> ( c ) );
                }
                out.push_back ( '"' );
                return out;
            };
            std::filesystem::path mapping = loo_linux::config_path ();
            std::string provider_arg, folder_arg, url_arg, user_arg, password_arg, client_id_arg, client_secret_arg,
                auto_arg;
            std::string mode_arg       = "sync";
            bool        password_stdin = false;
            for ( int i = 3; i < argc; ++i )
            {
                const std::string_view flag ( argv[ i ] );
                auto                   next_val = [ & ] () -> std::string
                {
                    if ( i + 1 >= argc )
                        throw std::runtime_error ( "Missing value for " + std::string ( flag ) );
                    return argv[ ++i ];
                };
                if ( flag == "--config" )
                    mapping = std::filesystem::absolute ( next_val () );
                else if ( flag == "--provider" )
                    provider_arg = next_val ();
                else if ( flag == "--folder" )
                    folder_arg = next_val ();
                else if ( flag == "--url" )
                    url_arg = next_val ();
                else if ( flag == "--user" )
                    user_arg = next_val ();
                else if ( flag == "--password" )
                    password_arg = next_val ();
                else if ( flag == "--password-stdin" )
                    password_stdin = true;
                else if ( flag == "--client-id" )
                    client_id_arg = next_val ();
                else if ( flag == "--client-secret" )
                    client_secret_arg = next_val ();
                else if ( flag == "--auto" )
                    auto_arg = next_val ();
                else if ( flag == "--mode" )
                    mode_arg = next_val ();
                else
                    throw std::runtime_error ( "Unknown cloud-sync option: " + std::string ( flag ) );
            }
            if ( password_stdin )
            {
                std::getline ( std::cin, password_arg );
                if ( !password_arg.empty () && password_arg.back () == '\r' )
                    password_arg.pop_back ();
            }
            auto print_status = [ & ] ( const loo_linux::config_sync::Options& opts )
            {
                bool has_secret      = false;
                bool drive_connected = false;
                if ( opts.provider != loo_linux::config_sync::Provider::onedrive )
                {
                    try
                    {
                        has_secret =
                            !loo_linux::config_sync::read_secret ( loo_linux::config_sync::credential_key ( opts ) )
                                 .empty ();
                    }
                    catch ( ... )
                    {
                    }
                }
                if ( opts.provider == loo_linux::config_sync::Provider::google_drive && !opts.client_id.empty () )
                {
                    try
                    {
                        drive_connected =
                            !loo_linux::config_sync::drive::account_id ( { opts.client_id, {} } ).empty ();
                    }
                    catch ( ... )
                    {
                    }
                }
                const auto resolved_folder =
                    ( opts.provider == loo_linux::config_sync::Provider::onedrive && opts.folder.empty () )
                        ? loo_linux::config_sync::onedrive_folder ()
                        : opts.folder;
                std::cout << "{\"provider\":" << json_esc ( loo_linux::config_sync::provider_name ( opts.provider ) )
                          << ",\"automatic\":" << ( opts.automatic ? "true" : "false" )
                          << ",\"url\":" << json_esc ( opts.url ) << ",\"user\":" << json_esc ( opts.user )
                          << ",\"client_id\":" << json_esc ( opts.client_id )
                          << ",\"folder\":" << json_esc ( resolved_folder.string () )
                          << ",\"has_secret\":" << ( has_secret ? "true" : "false" )
                          << ",\"drive_connected\":" << ( drive_connected ? "true" : "false" ) << "}\n";
            };
            if ( sub == "status" )
            {
                print_status ( loo_linux::config_sync::load_options ( mapping ) );
                return 0;
            }
            if ( sub == "configure" )
            {
                auto opts = loo_linux::config_sync::load_options ( mapping );
                if ( !provider_arg.empty () )
                    opts.provider = loo_linux::config_sync::parse_provider ( provider_arg );
                if ( !folder_arg.empty () )
                    opts.folder = std::filesystem::absolute ( folder_arg );
                if ( !url_arg.empty () )
                    opts.url = url_arg;
                if ( !user_arg.empty () )
                    opts.user = user_arg;
                if ( !client_id_arg.empty () )
                    opts.client_id = client_id_arg;
                if ( !auto_arg.empty () )
                {
                    if ( auto_arg != "0" && auto_arg != "1" && auto_arg != "true" && auto_arg != "false" )
                        throw std::runtime_error ( "--auto must be 0 or 1" );
                    opts.automatic = ( auto_arg == "1" || auto_arg == "true" );
                }
                if ( opts.provider == loo_linux::config_sync::Provider::webdav && opts.url.empty () )
                    throw std::runtime_error ( "WebDAV requires --url" );
                if ( opts.provider == loo_linux::config_sync::Provider::google_drive && opts.client_id.empty () )
                    throw std::runtime_error ( "Google Drive requires --client-id" );
                if ( opts.provider == loo_linux::config_sync::Provider::onedrive )
                {
                    const auto folder = opts.folder.empty () ? loo_linux::config_sync::onedrive_folder () : opts.folder;
                    if ( folder.empty () || !std::filesystem::is_directory ( folder ) )
                        throw std::runtime_error ( "Choose an existing OneDrive or local synced folder" );
                }
                if ( opts.provider == loo_linux::config_sync::Provider::webdav && !password_arg.empty () )
                {
                    loo_linux::config_sync::write_secret (
                        loo_linux::config_sync::credential_key ( opts ),
                        password_arg
                    );
                }
                else if (
                    opts.provider == loo_linux::config_sync::Provider::google_drive && !client_secret_arg.empty ()
                )
                {
                    loo_linux::config_sync::write_secret (
                        loo_linux::config_sync::credential_key ( opts ),
                        client_secret_arg
                    );
                }
                loo_linux::config_sync::save_options ( mapping, opts );
                print_status ( opts );
                return 0;
            }
            const auto opts = loo_linux::config_sync::load_options ( mapping );
            if ( sub == "drive-auth" )
            {
                if ( !consent () )
                    return 2;
                if ( opts.provider != loo_linux::config_sync::Provider::google_drive || opts.client_id.empty () )
                    throw std::runtime_error ( "Configure Google Drive client_id before authorizing" );
                const auto secret =
                    loo_linux::config_sync::read_secret ( loo_linux::config_sync::credential_key ( opts ) );
                loo_linux::config_sync::drive::authorize ( { opts.client_id, secret } );
                const auto acct = loo_linux::config_sync::drive::account_id ( { opts.client_id, {} } );
                std::cout << "{\"connected\":true,\"account\":" << json_esc ( acct ) << "}\n";
                return 0;
            }
            if ( sub == "drive-disconnect" )
            {
                auto updated = opts;
                loo_linux::config_sync::drive::disconnect ( { updated.client_id, {} } );
                updated.automatic = false;
                loo_linux::config_sync::save_options ( mapping, updated );
                std::cout << "{\"connected\":false}\n";
                return 0;
            }
            if ( sub == "sync" )
            {
                std::optional<std::string> live_status;
                bool                       live_device_ready = false;
                if ( loo_linux::running () )
                {
                    try
                    {
                        live_status = loo_linux::transact ( "status-json" );
                        if ( live_status->find ( "\"dpi\":" ) != std::string::npos )
                            live_device_ready = true;
                    }
                    catch ( ... )
                    {
                    }
                }
                const auto local   = loo_linux::config_sync::build_local_snapshot ( mapping, live_status );
                const auto mode    = loo_linux::config_sync::parse_mode ( mode_arg );
                const auto result  = loo_linux::config_sync::synchronize ( mapping, opts, local, mode );
                bool       applied = false;
                if ( result.status == loo_linux::config_sync::Status::download )
                {
                    const auto decoded = loo_backup::decode (
                        std::string_view (
                            reinterpret_cast<const char*> ( result.package.data () ),
                            result.package.size ()
                        )
                    );
                    const bool has_settings = std::any_of (
                        decoded.settings.begin (),
                        decoded.settings.end (),
                        [] ( const auto& v )
                        {
                            return v.has_value ();
                        }
                    );
                    const bool live_apply = has_settings && live_device_ready;
                    loo_linux::config_sync::apply_downloaded_mappings ( mapping, result.package, local, !live_apply );
                    if ( loo_linux::running () )
                    {
                        try
                        {
                            static_cast<void> ( loo_linux::transact ( "reload " + mapping.string () ) );
                        }
                        catch ( ... )
                        {
                        }
                    }
                    if ( live_apply )
                    {
                        for ( unsigned i = 0; i < decoded.settings.size (); ++i )
                        {
                            if ( !decoded.settings[ i ] )
                                continue;
                            const std::string key ( loo_backup::names[ i ] );
                            static_cast<void> (
                                loo_linux::transact ( "set " + key + " " + std::to_string ( *decoded.settings[ i ] ) )
                            );
                        }
                        try
                        {
                            live_status = loo_linux::transact ( "status-json" );
                        }
                        catch ( ... )
                        {
                        }
                    }
                    const auto actual_local = loo_linux::config_sync::build_local_snapshot (
                        mapping,
                        live_apply ? live_status : std::nullopt
                    );
                    loo_linux::config_sync::acknowledge_download ( mapping, opts, result, actual_local );
                    applied = true;
                }
                std::cout << "{\"status\":" << json_esc ( loo_linux::config_sync::status_name ( result.status ) )
                          << ",\"provider\":" << json_esc ( loo_linux::config_sync::provider_name ( opts.provider ) )
                          << ",\"applied\":" << ( applied ? "true" : "false" ) << "}\n";
                return 0;
            }
            throw std::runtime_error ( "Unknown cloud-sync command: " + sub );
        }
        if ( command == "disclaimer" )
        {
            std::cout << loo::notice_text << '\n';
            return 0;
        }
        if ( command == "accept-disclaimer" )
        {
            if ( !loo::accept_notice () )
                throw std::runtime_error ( "Cannot persist first-use acknowledgement" );
            std::cout << "Acknowledged third-party experimental software notice.\n";
            return 0;
        }
        if ( command == "check-disclaimer" )
            return consent () ? 0 : 2;
        if ( command == "check-config" || command == "run" || command == "reload" )
        {
            if ( argc > 3 )
                throw std::runtime_error ( "Expected at most one configuration path" );
            auto path = std::filesystem::absolute (
                argc > 2 ? std::filesystem::path ( argv[ 2 ] ) : loo_linux::config_path ()
            );
            const auto config = loo_linux::load ( path );
            if ( command == "check-config" )
            {
                std::cout << "Configuration valid\n";
                return 0;
            }
            if ( !consent () )
                return 2;
            if ( command == "run" )
                return loo_linux::run ( path );
            std::cout << loo_linux::dispatch ( "reload " + path.string () ) << '\n';
            return 0;
        }
        if ( command == "check-actions" || command == "play-actions" || command == "preview-ring" )
        {
            if ( argc != 3 )
                throw std::runtime_error ( "Expected one file path" );
            const auto path = std::filesystem::absolute ( argv[ 2 ] );
            if ( command == "check-actions" || command == "play-actions" )
            {
                const auto sequence = loo_linux::load_actions ( path );
                if ( command == "check-actions" )
                {
                    std::cout << "Action sequence valid: " << sequence.size () << " steps\n";
                    return 0;
                }
            }
            if ( !consent () )
                return 2;
            if ( command == "preview-ring" )
            {
                loo_linux::preview_ring ( path );
                std::cout << "{\"launched\":true}\n";
                return 0;
            }
            std::cout << loo_linux::dispatch ( "play-actions " + path.string () ) << '\n';
            return 0;
        }
        const bool mutation = command == "set" || command == "switch-host";
        if ( mutation && !consent () )
            return 2;
        if ( command == "set" )
        {
            if ( argc != 4 )
                throw std::runtime_error ( "Usage: logi-cli set NAME VALUE" );
            const auto value = loo_linux::number ( argv[ 3 ] );
            std::cout << loo_linux::dispatch ( "set " + std::string ( argv[ 2 ] ) + " " + std::to_string ( value ) )
                      << '\n';
            return 0;
        }
        if ( command == "switch-host" )
        {
            if ( argc != 3 )
                throw std::runtime_error ( "Usage: logi-cli switch-host SLOT" );
            std::cout << loo_linux::dispatch ( "switch-host " + std::to_string ( loo_linux::number ( argv[ 2 ] ) ) )
                      << '\n';
            return 0;
        }
        if ( command != "list" && command != "status" && command != "status-json" && command != "hosts"
             && command != "hosts-json" && command != "recover-input" && command != "stop" && command != "agent-status"
             && command != "agent-json" )
            throw std::runtime_error ( "Unknown or unsupported Linux command: " + command );
        if ( argc != 2 )
            throw std::runtime_error ( "Unexpected command arguments" );
        const auto result = loo_linux::dispatch ( command );
        if ( command == "stop" || command == "recover-input" )
        {
            for ( unsigned n = 0; n < 100 && loo_linux::running (); ++n )
                std::this_thread::sleep_for ( std::chrono::milliseconds ( 20 ) );
            if ( loo_linux::running () )
                throw std::runtime_error ( "Daemon acknowledged shutdown but has not released device ownership" );
        }
        std::cout << result << '\n';
        return 0;
    }
    catch ( const std::exception& e )
    {
        std::cerr << "Error: " << e.what () << '\n';
        return 1;
    }
}
