#include "../windows-native/continuous_media.hpp"
#include "autostart_linux.hpp"
#include "pairing_linux.hpp"
#include "ui_prefs.hpp"

#include <array>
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
} // namespace

int main ()
{
    namespace fs         = std::filesystem;
    const fs::path  temp = fs::temp_directory_path () / "logi-linux-feature-test";
    std::error_code ec;
    fs::remove_all ( temp, ec );
    fs::create_directories ( temp, ec );
    struct Guard
    {
        fs::path p;
        ~Guard ()
        {
            std::error_code e;
            fs::remove_all ( p, e );
        }
    } guard{ temp };

    try
    {
        // 1. UI preferences (tray, HUD, Flow) INI round-trip.
        loo_linux::UiPrefs prefs;
        prefs.close_to_tray        = true;
        prefs.hud_notifications    = false;
        prefs.flow_enabled         = true;
        prefs.flow_share_clipboard = false;
        prefs.flow_pin             = "PIN-9988";
        prefs.flow_port            = 59911;
        prefs.flow_udp_port        = 59912;
        prefs.flow_peer_host       = "192.168.1.50";
        prefs.flow_peer_port       = 59913;
        prefs.flow_peer_edge       = "left";
        prefs.flow_peer_slot       = 3;
        prefs.log_level            = "debug";

        const auto prefs_path = loo_linux::ui_prefs_path_for ( temp / "mappings.ini" );
        require ( loo_linux::save_ui_prefs ( prefs_path, prefs ), "Failed to save ui-settings.ini" );
        const auto loaded = loo_linux::load_ui_prefs ( prefs_path );
        require (
            loaded.close_to_tray && !loaded.hud_notifications && loaded.flow_enabled && !loaded.flow_share_clipboard
                && loaded.flow_pin == "PIN-9988" && loaded.flow_port == 59911 && loaded.flow_udp_port == 59912
                && loaded.flow_peer_host == "192.168.1.50" && loaded.flow_peer_port == 59913
                && loaded.flow_peer_edge == "left" && loaded.flow_peer_slot == 3 && loaded.log_level == "debug",
            "UI preferences INI round-trip mismatch"
        );

        // 1b. Autostart .desktop lifecycle in isolated XDG_CONFIG_HOME.
        const auto fake_cfg = temp / "xdg-cfg";
        require ( !loo_linux::autostart::is_enabled ( fake_cfg ), "Fresh autostart must default to disabled" );
        require (
            loo_linux::autostart::set_enabled ( true, fake_cfg, "/usr/bin/logi-options-open" ),
            "Failed to enable autostart"
        );
        require ( loo_linux::autostart::is_enabled ( fake_cfg ), "Autostart entry not detected after enable" );
        {
            std::ifstream desktop_in ( loo_linux::autostart::desktop_entry_path ( fake_cfg ) );
            std::string   body ( ( std::istreambuf_iterator<char> ( desktop_in ) ), {} );
            require (
                body.find ( "Exec=/usr/bin/logi-options-open --tray" ) != std::string::npos,
                "Autostart Exec line missing --tray"
            );
        }
        require ( loo_linux::autostart::set_enabled ( false, fake_cfg ), "Failed to disable autostart" );
        require ( !loo_linux::autostart::is_enabled ( fake_cfg ), "Autostart entry still enabled after disable" );

        // 1c. Invalid log level falls back to info.
        const auto bad_prefs = loo_linux::parse_ui_prefs ( "log_level=verbose\n" );
        require ( bad_prefs.log_level == "info", "Invalid log_level should fall back to info" );

        // 2. HID++ 0x0003 parsers.
        const std::array<logi::Byte, 5> serial_pkt{ 0x02, 0x12, 0xAB, 0xCD, 0xEF };
        const auto                      serial = loo_linux::pairing::parse_serial_unit_id_0003 ( serial_pkt );
        require ( serial && *serial == "12ABCDEF", "0x0003 serial parser mismatch" );

        const std::array<logi::Byte, 10> fw_pkt{ 0x00, 'R', 'Q', 'M', 0x01, 0x02, 0x00, 0x45, 0x00, 0x00 };
        const auto                       fw = loo_linux::pairing::parse_fw_version_0003 ( fw_pkt );
        require ( fw && *fw == "RQM 01.02.B0045", "0x0003 firmware parser mismatch" );

        // 3. bluetoothctl parsing & MAC validation.
        require ( loo_linux::pairing::is_valid_mac ( "E4:5F:01:2A:BC:99" ), "Valid MAC rejected" );
        require ( !loo_linux::pairing::is_valid_mac ( "not-a-mac" ), "Invalid MAC accepted" );
        auto devs = loo_linux::pairing::parse_bluetoothctl_devices (
            "Device E4:5F:01:2A:BC:99 MX Master 3S\n"
            "Device invalid-mac Ignore Me\n"
            "Device 11:22:33:44:55:66 Keyboard\n"
        );
        require (
            devs.size () == 2 && devs[ 0 ].address == "E4:5F:01:2A:BC:99" && devs[ 0 ].name == "MX Master 3S",
            "bluetoothctl devices parser mismatch"
        );
        loo_linux::pairing::parse_bluetoothctl_info (
            "Device E4:5F:01:2A:BC:99 (random)\n"
            "\tAlias: MX Master 3S\n"
            "\tPaired: yes\n"
            "\tTrusted: yes\n"
            "\tIcon: input-mouse\n"
            "\tConnected: yes\n",
            devs[ 0 ]
        );
        require (
            devs[ 0 ].paired && devs[ 0 ].trusted && devs[ 0 ].connected && devs[ 0 ].icon == "input-mouse",
            "bluetoothctl info parser mismatch"
        );

        // 4. Desktop Bluetooth launcher selection without launching anything.
        const auto gnome_plan = loo_linux::pairing::select_bluetooth_launcher (
            "ubuntu:GNOME",
            [] ( std::string_view exe )
            {
                return exe == "gnome-control-center" || exe == "systemsettings";
            }
        );
        require (
            gnome_plan.program == "gnome-control-center" && gnome_plan.args == std::vector<std::string>{ "bluetooth" },
            "GNOME launcher selection mismatch"
        );

        const auto kde_plan = loo_linux::pairing::select_bluetooth_launcher (
            "KDE",
            [] ( std::string_view exe )
            {
                return exe == "gnome-control-center" || exe == "systemsettings";
            }
        );
        require (
            kde_plan.program == "systemsettings" && kde_plan.args == std::vector<std::string>{ "kcm_bluetooth" },
            "KDE launcher selection mismatch"
        );

        const auto fallback_plan = loo_linux::pairing::select_bluetooth_launcher (
            "XFCE",
            [] ( std::string_view exe )
            {
                return exe == "blueman-manager";
            }
        );
        require (
            fallback_plan.program == "blueman-manager" && fallback_plan.args.empty (),
            "Fallback launcher selection mismatch"
        );

        const auto none_plan = loo_linux::pairing::select_bluetooth_launcher (
            "XFCE",
            [] ( std::string_view )
            {
                return false;
            }
        );
        require ( !none_plan.available (), "Empty PATH should return unavailable launcher" );

        // 5. Pairing snapshot JSON schema smoke check.
        loo_linux::pairing::PairingSnapshot snap;
        snap.device_name = "MX Master 3S";
        snap.host_slots.push_back ( { 1, true, true } );
        snap.host_slots.push_back ( { 2, false, false } );
        snap.bluetooth.push_back ( devs[ 0 ] );
        const auto json = loo_linux::pairing::pairing_snapshot_json ( snap );
        require (
            json.find ( "\"device\":\"MX Master 3S\"" ) != std::string::npos
                && json.find ( "\"host_slots\":[" ) != std::string::npos
                && json.find ( "\"bluetooth\":[" ) != std::string::npos,
            "Pairing snapshot JSON missing expected keys"
        );

        // 6. Portable continuous gesture presets & per-preset cooldowns.
        {
            pointer_gesture::ContinuousPreset preset;
            preset.start ( pointer_gesture::PresetKind::zoom_rotate );
            require ( preset.direction_locked (), "zoom_rotate must lock axis" );
            require (
                preset.move ( 80, 5, 1000, 60, 50 ) == std::optional<int>{ 2 },
                "Expected zoom_rotate right step"
            );
            require (
                !preset.move ( 0, 120, 1400, 60, 50 ).has_value (),
                "Locked axis must suppress orthogonal jitter"
            );
            preset.start ( pointer_gesture::PresetKind::app_nav );
            require ( preset.cooldown_ms ( 1 ) == 100 && preset.cooldown_ms ( 3 ) == 300, "app_nav cooldown mismatch" );
            preset.start ( pointer_gesture::PresetKind::media );
            require ( preset.cooldown_ms ( 1 ) == 400 && preset.cooldown_ms ( 3 ) == 0, "media cooldown mismatch" );
            require (
                pointer_gesture::preset_default_token ( pointer_gesture::PresetKind::zoom_rotate, 0 ) == "ZoomReset",
                "zoom_rotate click default mismatch"
            );
        }

        std::cout << "PASS: Linux UI prefs (tray/HUD/Flow), Bolt 0x0003 parsers, bluetoothctl parsers, continuous "
                     "gestures, and pairing launcher selection.\n";
        return 0;
    }
    catch ( const std::exception& e )
    {
        std::cerr << e.what () << '\n';
        return 1;
    }
}
