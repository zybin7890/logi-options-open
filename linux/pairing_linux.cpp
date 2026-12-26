#include "pairing_linux.hpp"

#include "../mouse.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <poll.h>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace loo_linux::pairing
{
namespace
{

std::string_view trim_sv ( std::string_view s )
{
    const auto a = s.find_first_not_of ( " \t\r\n" );
    if ( a == std::string_view::npos )
        return {};
    return s.substr ( a, s.find_last_not_of ( " \t\r\n" ) - a + 1 );
}

std::string lower_ascii ( std::string_view s )
{
    std::string out ( s );
    for ( char& c : out )
        c = static_cast<char> ( std::tolower ( static_cast<unsigned char> ( c ) ) );
    return out;
}

std::string json_escape ( std::string_view s )
{
    std::string    out   = "\"";
    constexpr char hex[] = "0123456789abcdef";
    for ( unsigned char c : s )
    {
        if ( c == '"' || c == '\\' )
        {
            out.push_back ( '\\' );
            out.push_back ( static_cast<char> ( c ) );
        }
        else if ( c < 32 )
        {
            out += "\\u00";
            out.push_back ( hex[ c >> 4 ] );
            out.push_back ( hex[ c & 15 ] );
        }
        else
            out.push_back ( static_cast<char> ( c ) );
    }
    out.push_back ( '"' );
    return out;
}

std::optional<std::string> run_capture_argv ( const std::vector<std::string>& argv, int timeout_ms = 3000 )
{
    if ( argv.empty () || !executable_in_path ( argv.front () ) )
        return std::nullopt;
    int pipes[ 2 ];
    if ( pipe2 ( pipes, O_CLOEXEC | O_NONBLOCK ) < 0 )
        return std::nullopt;
    const pid_t pid = fork ();
    if ( pid < 0 )
    {
        close ( pipes[ 0 ] );
        close ( pipes[ 1 ] );
        return std::nullopt;
    }
    if ( pid == 0 )
    {
        close ( pipes[ 0 ] );
        dup2 ( pipes[ 1 ], STDOUT_FILENO );
        const int devnull = open ( "/dev/null", O_RDWR );
        if ( devnull >= 0 )
        {
            dup2 ( devnull, STDIN_FILENO );
            dup2 ( devnull, STDERR_FILENO );
            if ( devnull > 2 )
                close ( devnull );
        }
        if ( pipes[ 1 ] > 2 )
            close ( pipes[ 1 ] );
        std::vector<char*> args;
        args.reserve ( argv.size () + 1 );
        for ( const auto& s : argv )
            args.push_back ( const_cast<char*> ( s.c_str () ) );
        args.push_back ( nullptr );
        execvp ( args[ 0 ], args.data () );
        _exit ( 127 );
    }
    close ( pipes[ 1 ] );
    std::string output;
    const auto  deadline = std::chrono::steady_clock::now () + std::chrono::milliseconds ( timeout_ms );
    char        buf[ 4096 ];
    for ( ;; )
    {
        const auto now = std::chrono::steady_clock::now ();
        if ( now >= deadline )
        {
            kill ( pid, SIGKILL );
            break;
        }
        const int wait_ms =
            static_cast<int> ( std::chrono::duration_cast<std::chrono::milliseconds> ( deadline - now ).count () );
        pollfd    pfd{ pipes[ 0 ], POLLIN, 0 };
        const int rc = poll ( &pfd, 1, std::min ( wait_ms, 250 ) );
        if ( rc > 0 && ( pfd.revents & ( POLLIN | POLLHUP ) ) )
        {
            const ssize_t n = read ( pipes[ 0 ], buf, sizeof ( buf ) );
            if ( n > 0 )
            {
                output.append ( buf, static_cast<std::size_t> ( n ) );
                if ( output.size () > 262144 )
                    break;
            }
            else if ( n == 0 )
            {
                break;
            }
        }
        else if ( rc == 0 )
        {
            int status{};
            if ( waitpid ( pid, &status, WNOHANG ) == pid )
            {
                while ( true )
                {
                    const ssize_t n = read ( pipes[ 0 ], buf, sizeof ( buf ) );
                    if ( n <= 0 )
                        break;
                    output.append ( buf, static_cast<std::size_t> ( n ) );
                }
                close ( pipes[ 0 ] );
                return WIFEXITED ( status ) && WEXITSTATUS ( status ) == 0 ? std::optional ( output ) : std::nullopt;
            }
        }
    }
    close ( pipes[ 0 ] );
    int status{};
    waitpid ( pid, &status, 0 );
    return WIFEXITED ( status ) && WEXITSTATUS ( status ) == 0 ? std::optional ( output ) : std::nullopt;
}

std::optional<std::string> read_slot_fw ( logi::Channel& channel, logi::Byte slot )
{
    const auto idx = logi::feature ( channel, slot, 0x0003 );
    if ( !idx )
        return std::nullopt;
    const auto info = channel.request ( slot, idx, 0 );
    if ( !info || info.packet.data ().empty () )
        return std::nullopt;
    const unsigned entities = std::min<unsigned> ( info.packet.data ()[ 0 ], 8 );
    for ( unsigned e = 0; e < entities; ++e )
    {
        const auto fw = channel.request ( slot, idx, 1, { static_cast<logi::Byte> ( e ) } );
        if ( fw && !fw.packet.data ().empty () && fw.packet.data ()[ 0 ] == 0 )
        {
            if ( auto parsed = parse_fw_version_0003 ( fw.packet.data () ) )
                return parsed;
        }
    }
    return std::nullopt;
}

std::optional<std::string> read_slot_serial ( logi::Channel& channel, logi::Byte slot )
{
    const auto idx = logi::feature ( channel, slot, 0x0003 );
    if ( !idx )
        return std::nullopt;
    const auto info = channel.request ( slot, idx, 0 );
    if ( !info || info.packet.data ().size () < 5 )
        return std::nullopt;
    return parse_serial_unit_id_0003 ( info.packet.data () );
}

} // namespace

std::optional<std::string> parse_fw_version_0003 ( std::span<const logi::Byte> data )
{
    if ( data.size () < 8 )
        return std::nullopt;
    std::string prefix;
    for ( std::size_t i = 1; i <= 3; ++i )
        if ( data[ i ] >= 32 && data[ i ] < 127 )
            prefix.push_back ( static_cast<char> ( data[ i ] ) );
    const unsigned major = ( data[ 4 ] >> 4 ) * 10 + ( data[ 4 ] & 0x0F );
    const unsigned minor = ( data[ 5 ] >> 4 ) * 10 + ( data[ 5 ] & 0x0F );
    const unsigned build = ( ( static_cast<unsigned> ( data[ 6 ] ) >> 4 ) * 1000 ) + ( ( data[ 6 ] & 0x0F ) * 100 )
                         + ( ( static_cast<unsigned> ( data[ 7 ] ) >> 4 ) * 10 ) + ( data[ 7 ] & 0x0F );
    char           buf[ 64 ]{};
    if ( !prefix.empty () )
    {
        std::snprintf ( buf, sizeof ( buf ), "%s %02u.%02u.B%04u", prefix.c_str (), major, minor, build );
    }
    else
    {
        std::snprintf (
            buf,
            sizeof ( buf ),
            "%u.%u.%u",
            static_cast<unsigned> ( data[ 4 ] ),
            static_cast<unsigned> ( data[ 5 ] ),
            ( static_cast<unsigned> ( data[ 6 ] ) << 8 ) | data[ 7 ]
        );
    }
    return std::string ( buf );
}

std::optional<std::string> parse_serial_unit_id_0003 ( std::span<const logi::Byte> data )
{
    if ( data.size () < 5 )
        return std::nullopt;
    char buf[ 16 ]{};
    std::snprintf ( buf, sizeof ( buf ), "%02X%02X%02X%02X", data[ 1 ], data[ 2 ], data[ 3 ], data[ 4 ] );
    std::string serial ( buf );
    return serial == "00000000" ? std::nullopt : std::optional ( serial );
}

bool is_valid_mac ( std::string_view mac )
{
    if ( mac.size () != 17 )
        return false;
    for ( std::size_t i = 0; i < 17; ++i )
    {
        if ( i % 3 == 2 )
        {
            if ( mac[ i ] != ':' )
                return false;
        }
        else if ( !std::isxdigit ( static_cast<unsigned char> ( mac[ i ] ) ) )
        {
            return false;
        }
    }
    return true;
}

std::vector<BluetoothDevice> parse_bluetoothctl_devices ( std::string_view output )
{
    std::vector<BluetoothDevice> devices;
    while ( !output.empty () )
    {
        const auto nl   = output.find ( '\n' );
        const auto line = trim_sv ( output.substr ( 0, nl ) );
        output          = ( nl == std::string_view::npos ) ? std::string_view{} : output.substr ( nl + 1 );
        if ( !line.starts_with ( "Device " ) )
            continue;
        const auto rest = trim_sv ( line.substr ( 7 ) );
        if ( rest.size () < 17 )
            continue;
        const auto mac = rest.substr ( 0, 17 );
        if ( !is_valid_mac ( mac ) )
            continue;
        std::string name;
        if ( rest.size () > 18 && rest[ 17 ] == ' ' )
            name = std::string ( trim_sv ( rest.substr ( 18 ) ) );
        devices.push_back (
            { std::string ( mac ), name.empty () ? std::string ( mac ) : std::move ( name ), false, false, false, {} }
        );
    }
    return devices;
}

void parse_bluetoothctl_info ( std::string_view output, BluetoothDevice& device )
{
    while ( !output.empty () )
    {
        const auto nl   = output.find ( '\n' );
        const auto line = trim_sv ( output.substr ( 0, nl ) );
        output          = ( nl == std::string_view::npos ) ? std::string_view{} : output.substr ( nl + 1 );
        if ( line.starts_with ( "Alias: " ) )
            device.name = std::string ( trim_sv ( line.substr ( 7 ) ) );
        else if ( line.starts_with ( "Paired: " ) )
            device.paired = trim_sv ( line.substr ( 8 ) ) == "yes";
        else if ( line.starts_with ( "Trusted: " ) )
            device.trusted = trim_sv ( line.substr ( 9 ) ) == "yes";
        else if ( line.starts_with ( "Connected: " ) )
            device.connected = trim_sv ( line.substr ( 11 ) ) == "yes";
        else if ( line.starts_with ( "Icon: " ) )
            device.icon = std::string ( trim_sv ( line.substr ( 6 ) ) );
    }
}

bool executable_in_path ( std::string_view program )
{
    if ( program.empty () )
        return false;
    if ( program.find ( '/' ) != std::string_view::npos )
    {
        return ::access ( std::string ( program ).c_str (), X_OK ) == 0;
    }
    const char* path_env = std::getenv ( "PATH" );
    if ( !path_env )
        return false;
    std::string_view paths ( path_env );
    while ( !paths.empty () )
    {
        const auto colon = paths.find ( ':' );
        const auto dir   = paths.substr ( 0, colon );
        paths            = ( colon == std::string_view::npos ) ? std::string_view{} : paths.substr ( colon + 1 );
        if ( dir.empty () )
            continue;
        std::filesystem::path candidate = std::filesystem::path ( dir ) / std::string ( program );
        if ( ::access ( candidate.c_str (), X_OK ) == 0 )
            return true;
    }
    return false;
}

LaunchPlan select_bluetooth_launcher ( std::string_view desktop_env, const ExecutableLookup& exists )
{
    const auto has     = exists ? exists : ExecutableLookup ( executable_in_path );
    const auto desktop = lower_ascii ( desktop_env );
    const bool is_kde  = desktop.find ( "kde" ) != std::string::npos || desktop.find ( "plasma" ) != std::string::npos;
    const bool is_gnome =
        desktop.find ( "gnome" ) != std::string::npos || desktop.find ( "ubuntu" ) != std::string::npos;

    auto try_kde = [ & ] () -> std::optional<LaunchPlan>
    {
        if ( has ( "systemsettings" ) )
            return LaunchPlan{ "systemsettings", { "kcm_bluetooth" } };
        if ( has ( "kcmshell6" ) )
            return LaunchPlan{ "kcmshell6", { "kcm_bluetooth" } };
        if ( has ( "bluedevil-wizard" ) )
            return LaunchPlan{ "bluedevil-wizard", {} };
        return std::nullopt;
    };
    auto try_gnome = [ & ] () -> std::optional<LaunchPlan>
    {
        if ( has ( "gnome-control-center" ) )
            return LaunchPlan{ "gnome-control-center", { "bluetooth" } };
        return std::nullopt;
    };

    if ( is_kde )
    {
        if ( auto p = try_kde () )
            return *p;
    }
    else if ( is_gnome )
    {
        if ( auto p = try_gnome () )
            return *p;
    }
    if ( auto p = try_gnome () )
        return *p;
    if ( auto p = try_kde () )
        return *p;
    if ( has ( "blueman-manager" ) )
        return LaunchPlan{ "blueman-manager", {} };
    if ( has ( "xdg-open" ) )
        return LaunchPlan{ "xdg-open", { "bluetooth://" } };
    return {};
}

std::vector<BluetoothDevice> query_bluetooth_devices ()
{
    const auto listed = run_capture_argv ( { "bluetoothctl", "devices" } );
    if ( !listed )
        return {};
    auto devices = parse_bluetoothctl_devices ( *listed );
    if ( const auto paired = run_capture_argv ( { "bluetoothctl", "devices", "Paired" } ) )
    {
        for ( const auto& p : parse_bluetoothctl_devices ( *paired ) )
        {
            for ( auto& d : devices )
                if ( d.address == p.address )
                    d.paired = true;
        }
    }
    if ( const auto connected = run_capture_argv ( { "bluetoothctl", "devices", "Connected" } ) )
    {
        for ( const auto& c : parse_bluetoothctl_devices ( *connected ) )
        {
            for ( auto& d : devices )
                if ( d.address == c.address )
                    d.connected = true;
        }
    }
    for ( auto& dev : devices )
    {
        if ( const auto info = run_capture_argv ( { "bluetoothctl", "info", dev.address }, 1500 ) )
            parse_bluetoothctl_info ( *info, dev );
    }
    return devices;
}

bool launch_bluetooth_pairing ( std::string& tool_used, std::string& error_out )
{
    const char* desktop = std::getenv ( "XDG_CURRENT_DESKTOP" );
    const auto  plan    = select_bluetooth_launcher ( desktop ? desktop : "" );
    if ( !plan.available () )
    {
        error_out = "No desktop Bluetooth pairing utility found (checked gnome-control-center, systemsettings, "
                    "blueman-manager, xdg-open).";
        return false;
    }
    int pipes[ 2 ];
    if ( pipe2 ( pipes, O_CLOEXEC ) < 0 )
    {
        error_out = "Cannot create launch pipe";
        return false;
    }
    const pid_t pid = fork ();
    if ( pid < 0 )
    {
        close ( pipes[ 0 ] );
        close ( pipes[ 1 ] );
        error_out = "Cannot fork Bluetooth pairing helper";
        return false;
    }
    if ( pid == 0 )
    {
        close ( pipes[ 0 ] );
        setsid ();
        std::vector<char*> argv;
        argv.push_back ( const_cast<char*> ( plan.program.c_str () ) );
        for ( const auto& a : plan.args )
            argv.push_back ( const_cast<char*> ( a.c_str () ) );
        argv.push_back ( nullptr );
        execvp ( argv[ 0 ], argv.data () );
        const int  err     = errno;
        const auto written = write ( pipes[ 1 ], &err, sizeof ( err ) );
        static_cast<void> ( written );
        _exit ( 127 );
    }
    close ( pipes[ 1 ] );
    int           err{};
    const ssize_t n = read ( pipes[ 0 ], &err, sizeof ( err ) );
    close ( pipes[ 0 ] );
    if ( n > 0 )
    {
        waitpid ( pid, nullptr, 0 );
        error_out = "Failed to start " + plan.program;
        return false;
    }
    tool_used = plan.program;
    return true;
}

PairingSnapshot collect_pairing_snapshot ( bool query_hid )
{
    PairingSnapshot snap;
    snap.bluetooth = query_bluetooth_devices ();
    if ( !query_hid )
    {
        snap.note = "HID probe skipped while daemon owns device; query hosts via IPC.";
        return snap;
    }

    for ( const auto& iface : logi::enumerate () )
    {
        if ( !iface.receiver )
            continue;
        logi::Channel channel ( iface );
        if ( !channel.valid () )
            continue;
        ReceiverInfo rec;
        rec.product_id = iface.product;
        rec.kind       = ( iface.product == 0xc548 ) ? "Logi Bolt" : "Unifying/Receiver";
        if ( auto rfw = read_slot_fw ( channel, 0xFF ) )
            rec.firmware = *rfw;
        for ( unsigned slot = 1; slot <= 6; ++slot )
        {
            const auto dev = logi::probe ( channel, static_cast<logi::Byte> ( slot ) );
            if ( !dev )
                continue;
            ReceiverSlot entry;
            entry.slot       = slot;
            entry.product_id = iface.product;
            entry.name       = dev->name;
            entry.active     = true;
            if ( auto ser = read_slot_serial ( channel, static_cast<logi::Byte> ( slot ) ) )
                entry.serial = *ser;
            if ( auto fw = read_slot_fw ( channel, static_cast<logi::Byte> ( slot ) ) )
                entry.firmware = *fw;
            rec.entries.push_back ( std::move ( entry ) );
        }
        snap.receivers.push_back ( std::move ( rec ) );
    }

    if ( auto mouse = logi::connect ( nullptr, false ) )
    {
        snap.device_name = mouse->device.name;
        for ( const auto& h : logi::hosts ( *mouse ) )
        {
            snap.host_slots.push_back ( { h.slot, h.current, h.paired } );
        }
    }
    return snap;
}

std::string pairing_snapshot_json ( const PairingSnapshot& snap )
{
    std::ostringstream out;
    out << "{\"device\":" << json_escape ( snap.device_name ) << ",\"guidance\":" << json_escape ( bolt_guidance_text )
        << ",\"note\":" << json_escape ( snap.note ) << ",\"receivers\":[";
    bool first_rec = true;
    for ( const auto& rec : snap.receivers )
    {
        if ( !first_rec )
            out << ',';
        first_rec = false;
        char pid_buf[ 16 ]{};
        std::snprintf ( pid_buf, sizeof ( pid_buf ), "046d:%04x", rec.product_id );
        out << "{\"product\":" << json_escape ( pid_buf ) << ",\"kind\":" << json_escape ( rec.kind )
            << ",\"firmware\":" << json_escape ( rec.firmware ) << ",\"slots\":[";
        bool first_slot = true;
        for ( const auto& s : rec.entries )
        {
            if ( !first_slot )
                out << ',';
            first_slot = false;
            out << "{\"slot\":" << s.slot << ",\"name\":" << json_escape ( s.name )
                << ",\"serial\":" << json_escape ( s.serial ) << ",\"firmware\":" << json_escape ( s.firmware )
                << ",\"active\":" << ( s.active ? "true" : "false" ) << '}';
        }
        out << "]}";
    }
    out << "],\"host_slots\":[";
    bool first_host = true;
    for ( const auto& h : snap.host_slots )
    {
        if ( !first_host )
            out << ',';
        first_host = false;
        out << "{\"slot\":" << h.slot << ",\"current\":" << ( h.current ? "true" : "false" )
            << ",\"paired\":" << ( h.paired ? ( *h.paired ? "true" : "false" ) : "null" ) << '}';
    }
    out << "],\"bluetooth\":[";
    bool first_bt = true;
    for ( const auto& b : snap.bluetooth )
    {
        if ( !first_bt )
            out << ',';
        first_bt = false;
        out << "{\"address\":" << json_escape ( b.address ) << ",\"name\":" << json_escape ( b.name )
            << ",\"paired\":" << ( b.paired ? "true" : "false" )
            << ",\"connected\":" << ( b.connected ? "true" : "false" )
            << ",\"trusted\":" << ( b.trusted ? "true" : "false" ) << ",\"icon\":" << json_escape ( b.icon ) << '}';
    }
    out << "]}";
    return out.str ();
}

bool set_receiver_pairing_lock ( bool open, unsigned timeout_seconds, std::string& error_out )
{
    for ( const auto& iface : logi::enumerate () )
    {
        if ( !iface.receiver )
            continue;
        logi::Channel channel ( iface );
        if ( !channel.valid () )
        {
            error_out = "Cannot open Logitech receiver hidraw device; check permissions or stop daemon.";
            return false;
        }
        const logi::Byte flag  = open ? 0x01 : 0x02;
        const logi::Byte secs  = static_cast<logi::Byte> ( open ? std::min ( timeout_seconds, 60u ) : 0u );
        const auto       reply = channel.request ( 0xFF, 0x80, 0xB2, { flag, secs } );
        if ( reply )
            return true;
        error_out = "Receiver did not acknowledge pairing lock command (HID++ 1.0 register 0xB2).";
        return false;
    }
    error_out = "No Logitech Bolt/Unifying receiver detected.";
    return false;
}

} // namespace loo_linux::pairing
