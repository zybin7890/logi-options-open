#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// clang-format off
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "reject_effects.hpp"
#include "../ui_settings.hpp"
#include "../options_plus_import.hpp"
#include "../smart_system_macros.hpp"
#include "../zip_codec.hpp"
#include "../ring_profile_package.hpp"
#include "../pairing.hpp"
#include "../flow.hpp"
#include "../continuous_media.hpp"
#include "../../configuration_backup.hpp"
#include "../remap.cpp"
// clang-format on

int choose_ring_action ( std::span<const std::wstring>, HANDLE, bool, std::span<const RingIcon>, float )
{
    return -1;
}

namespace
{
bool parse_text ( const char* text, Mappings& result )
{
    std::istringstream input ( text );
    return parse_mappings ( input, result );
}
} // namespace

int main ()
{
    namespace fs              = std::filesystem;
    const auto      temp_root = fs::temp_directory_path () / L"loginative_parity_test";
    std::error_code ec;
    fs::remove_all ( temp_root, ec );
    fs::create_directories ( temp_root, ec );

    // 1. ui_settings round-trip persistence & tr/scale helpers
    {
        const auto            mapping_ini = temp_root / L"mappings.ini";
        ui_settings::Settings s;
        s.theme                = ui_settings::Theme::light;
        s.language             = ui_settings::Language::en_us;
        s.ring_size            = ui_settings::RingSize::large;
        s.notify_low_battery   = false;
        s.notify_locks         = true;
        s.notify_mic           = false;
        s.close_to_tray        = false;
        s.flow_enabled         = true;
        s.flow_share_clipboard = true;
        s.flow_hold_ctrl       = true;
        s.flow_edge_corners    = false;
        s.flow_pin             = L"PIN-9981";
        s.flow_port            = 59901;
        s.flow_peers.push_back (
            { L"peer-2", L"Workstation-B", L"192.168.1.42", 59902, ui_settings::FlowEdge::left, 3, 2560, 1440 }
        );
        assert ( ui_settings::save ( mapping_ini, s ) );

        const auto loaded = ui_settings::load ( mapping_ini );
        assert ( loaded.theme == ui_settings::Theme::light );
        assert ( loaded.language == ui_settings::Language::en_us );
        assert ( loaded.ring_size == ui_settings::RingSize::large );
        assert ( !loaded.notify_low_battery && loaded.notify_locks && !loaded.notify_mic );
        assert ( !loaded.close_to_tray );
        assert (
            loaded.flow_enabled && loaded.flow_share_clipboard && loaded.flow_hold_ctrl && !loaded.flow_edge_corners
        );
        assert ( loaded.flow_pin == L"PIN-9981" );
        assert ( loaded.flow_port == 59901 );
        assert ( loaded.flow_peers.size () == 1 );
        assert ( loaded.flow_peers[ 0 ].name == L"Workstation-B" );
        assert ( loaded.flow_peers[ 0 ].edge == ui_settings::FlowEdge::left );
        assert ( loaded.flow_peers[ 0 ].host_slot == 3 );
        assert ( loaded.flow_peers[ 0 ].screen_width == 2560 && loaded.flow_peers[ 0 ].screen_height == 1440 );
        assert ( ui_settings::ring_scale ( ui_settings::RingSize::small ) < 0.9f );
        assert ( ui_settings::ring_scale ( ui_settings::RingSize::large ) > 1.1f );
        assert ( std::wstring ( ui_settings::tr ( ui_settings::Language::en_us, L"中文", L"EN" ) ) == L"EN" );
    }

    // 2. zip_codec + .lp5 ZIP container round-trip (Stored + manifest + icon payload)
    {
        ring_metadata::Settings meta;
        meta.adaptive                    = true;
        meta.active[ L"global" ]         = L"ring";
        meta.icons[ L"ring" ][ 0 ].text  = L"Lock";
        meta.icons[ L"ring" ][ 0 ].glyph = L"lock";
        const auto lp5 =
            ring_profile_package::encode_lp5 ( L"[ring]\nLock=LockWorkStation\nVolume=VolumeUp\n", meta, L"WorkRing" );
        assert ( zip_codec::is_zip ( lp5 ) );
        const auto entries = zip_codec::unpack ( lp5 );
        assert ( entries.contains ( "manifest.json" ) );
        assert ( entries.contains ( "ring_profile.ini" ) );
        const auto pkg = ring_profile_package::decode_bytes ( lp5 );
        assert ( pkg.source.find ( L"LockWorkStation" ) != std::wstring::npos );
        const auto parsed_meta = ring_metadata::read ( pkg.source );
        assert ( parsed_meta.adaptive );
        assert ( parsed_meta.icons.at ( L"ring" )[ 0 ].glyph == L"lock" );
    }

    // 3. pairing HID++ 0x0003 parsers + BT enumeration smoke check
    {
        const logi::Byte serial_pkt[ 5 ]{ 0x02, 0x12, 0xAB, 0xCD, 0xEF };
        const auto       serial = pairing::parse_serial_unit_id ( serial_pkt );
        assert ( serial && *serial == L"12ABCDEF" );

        // FW v01.02 build B0045 (BCD: prefix RQM, ver1=0x01, ver2=0x02, build_hi=0x00, build_lo=0x45)
        const logi::Byte fw_pkt[ 10 ]{ 0x00, 'R', 'Q', 'M', 0x01, 0x02, 0x00, 0x45, 0x00, 0x00 };
        const auto       fw = pairing::parse_fw_version ( fw_pkt );
        assert ( fw && *fw == L"RQM 01.02.B0045" );

        const auto bt = pairing::enumerate_bluetooth_devices ();
        (void) bt;
    }

    // 4. flow pure logic + BCrypt HMAC + live 127.0.0.1 two-instance TCP loopback + clipboard
    {
        ui_settings::FlowPeerConfig
            peer{ L"p1", L"PeerOne", L"127.0.0.1", 0, ui_settings::FlowEdge::right, 2, 1920, 1080 };
        const std::vector<ui_settings::FlowPeerConfig> peers{ peer };
        const RECT                                     desk{ 0, 0, 1920, 1080 };

        // Corner deadzone blocks y=5 when corner_deadzone=true
        assert ( !flow::evaluate_edge_hit ( { 1919, 5 }, desk, peers, false, false, true ).has_value () );
        // Hold Ctrl requirement
        assert ( !flow::evaluate_edge_hit ( { 1919, 540 }, desk, peers, true, false, true ).has_value () );
        // Valid right-edge hit
        const auto hit = flow::evaluate_edge_hit ( { 1919, 540 }, desk, peers, true, true, true );
        assert ( hit && hit->peer_index == 0 && hit->edge == ui_settings::FlowEdge::right );
        assert ( hit->normalized_axis > 0.48 && hit->normalized_axis < 0.52 );

        // Arrival cursor mapping (entering left edge of target screen)
        const auto arrived = flow::map_arrival_cursor ( desk, ui_settings::FlowEdge::left, 0.5 );
        assert ( arrived.x == 6 && arrived.y >= 530 && arrived.y <= 550 );

        // Deterministic HMAC-SHA256 via BCrypt
        const auto mac1 = flow::hmac_sha256_hex ( "LOGI2026", "hello-flow" );
        const auto mac2 = flow::hmac_sha256_hex ( "LOGI2026", "hello-flow" );
        const auto mac3 = flow::hmac_sha256_hex ( "OTHERPIN", "hello-flow" );
        assert ( mac1.size () == 64 && mac1 == mac2 && mac1 != mac3 );

        // Live 127.0.0.1 two-instance TCP edge transfer + wrong-PIN rejection + replay rejection + empty/malformed
        // clipboard + UDP loopback discovery
        flow::Controller            receiver;
        bool                        received       = false;
        unsigned                    clip_callbacks = 0;
        std::wstring                received_clip;
        std::wstring                last_clip_only;
        bool                        discovered = false;
        flow::Controller::Callbacks cb;
        cb.on_edge_enter = [ & ] ( const flow::EdgeEvent& ev )
        {
            received      = true;
            received_clip = ev.clipboard_text;
        };
        cb.on_clipboard = [ & ] ( const std::wstring& text )
        {
            ++clip_callbacks;
            last_clip_only = text;
        };
        cb.on_discovered = [ & ] ( const flow::DiscoveredPeer& )
        {
            discovered = true;
        };
        assert ( receiver.start ( 0, "PIN-TEST-2026", "node-b", "NodeB", 1920, 1080, std::move ( cb ), true, 0 ) );
        peer.port               = receiver.bound_port ();
        const unsigned udp_port = receiver.bound_udp_port ();
        assert ( peer.port != 0 && udp_port != 0 );

        flow::Controller sender;
        assert ( sender.ping_peer ( L"127.0.0.1", peer.port, "PIN-TEST-2026", 1000 ) );
        assert ( !sender.ping_peer ( L"127.0.0.1", peer.port, "WRONG-PIN", 800 ) );
        assert ( sender.send_edge_switch ( peer, 0.5, L"ClipPayload-中文", "PIN-TEST-2026", 1000 ) );
        for ( int i = 0; i < 40 && !received; ++i )
            Sleep ( 10 );
        assert ( received && received_clip == L"ClipPayload-中文" );

        // Large buffered clipboard transfer + empty clipboard transfer
        const std::wstring large_clip ( 4096, L'A' );
        assert ( sender.send_clipboard ( peer, large_clip, "PIN-TEST-2026", 1500 ) );
        for ( int i = 0; i < 40 && clip_callbacks < 1; ++i )
            Sleep ( 10 );
        assert ( clip_callbacks == 1 && last_clip_only == large_clip );

        assert ( sender.send_clipboard ( peer, L"", "PIN-TEST-2026", 1000 ) );
        for ( int i = 0; i < 40 && clip_callbacks < 2; ++i )
            Sleep ( 10 );
        assert ( clip_callbacks == 2 && last_clip_only.empty () );

        // Oversized clipboard rejected before sending
        assert ( !sender.send_clipboard ( peer, std::wstring ( 1024 * 1024, L'X' ), "PIN-TEST-2026", 1000 ) );

        // Raw replay protection & malformed hex rejection
        {
            auto raw_send = [ & ] ( const std::string& frame ) -> std::string
            {
                SOCKET s = socket ( AF_INET, SOCK_STREAM, IPPROTO_TCP );
                if ( s == INVALID_SOCKET )
                    return {};
                sockaddr_in addr{};
                addr.sin_family = AF_INET;
                addr.sin_port   = htons ( static_cast<u_short> ( peer.port ) );
                inet_pton ( AF_INET, "127.0.0.1", &addr.sin_addr );
                if ( connect ( s, reinterpret_cast<const sockaddr*> ( &addr ), sizeof ( addr ) ) != 0 )
                {
                    closesocket ( s );
                    return {};
                }
                const std::string wire = frame + "\n";
                send ( s, wire.data (), static_cast<int> ( wire.size () ), 0 );
                char      buf[ 256 ]{};
                const int n = recv ( s, buf, sizeof ( buf ) - 1, 0 );
                closesocket ( s );
                return n > 0 ? std::string ( buf, static_cast<std::size_t> ( n ) ) : std::string{};
            };
            const std::string replay_nonce = "FIXEDNONCE0000000000000000000001";
            const std::string ping_body    = "PING";
            const std::string ping_mac     = flow::hmac_sha256_hex ( "PIN-TEST-2026", replay_nonce + "|" + ping_body );
            const std::string ping_frame   = ping_mac + "|" + replay_nonce + "|" + ping_body;
            assert ( raw_send ( ping_frame ).starts_with ( "OK PONG" ) );
            assert ( raw_send ( ping_frame ).starts_with ( "ERR REPLAY" ) );

            const std::string bad_nonce = "BADHEXNONCE000000000000000000002";
            const std::string bad_body  = "CLIP ZZZZ";
            const std::string bad_mac   = flow::hmac_sha256_hex ( "PIN-TEST-2026", bad_nonce + "|" + bad_body );
            assert ( raw_send ( bad_mac + "|" + bad_nonce + "|" + bad_body ).starts_with ( "ERR FORMAT" ) );
            assert ( clip_callbacks == 2 );
        }

        // Loopback UDP presence discovery
        assert ( sender.start ( 0, "PIN-TEST-2026", "node-a", "NodeA-中文", 2560, 1440, {}, false ) );
        sender.broadcast_presence ( udp_port, "127.0.0.1" );
        for ( int i = 0; i < 40 && !discovered; ++i )
            Sleep ( 10 );
        const auto peers_found = receiver.discovered_peers ();
        sender.stop ();
        receiver.stop ();
        assert ( discovered && peers_found.size () == 1 );
        assert ( peers_found[ 0 ].id == L"node-a" && peers_found[ 0 ].name == L"NodeA-中文" );
        assert ( peers_found[ 0 ].screen_width == 2560 && peers_found[ 0 ].screen_height == 1440 );
    }

    // 5. ContinuousPreset ZoomRotate direction lock + cooldown + click reset
    {
        pointer_gesture::ContinuousPreset preset;
        preset.start ( pointer_gesture::PresetKind::zoom_rotate );
        // Move past threshold horizontally -> locks horizontal (right=2 => ZoomIn), never emits up/down
        const auto first = preset.move ( 90, 10, 1000, 70, 55 );
        assert ( first && *first == 2 );
        assert ( preset.engaged () );
        // Within 300ms cooldown no trigger
        assert ( !preset.move ( 80, 0, 1100, 70, 55 ).has_value () );
        // Vertical jitter while locked horizontal (after cooldown) should NOT emit rotate (up=3 / down=4)
        const auto jitter = preset.move ( -80, 120, 1350, 70, 55 );
        assert ( !jitter.has_value () );
        // After 300ms cooldown, another horizontal step fires
        const auto second = preset.move ( -75, 0, 1400, 70, 55 );
        assert ( second && *second == 1 );

        // AppNav, WindowManagement, ArrangeWindows also enforce direction locking
        for (
            const auto kind :
            { pointer_gesture::PresetKind::app_nav,
                pointer_gesture::PresetKind::window_management,
                pointer_gesture::PresetKind::arrange_windows }
        )
        {
            preset.start ( kind );
            assert ( preset.direction_locked () );
            const auto h = preset.move ( 90, 5, 2000, 70, 55 );
            assert ( h && *h == 2 );
            assert ( !preset.move ( 0, 120, 2400, 70, 55 ).has_value () );
        }

        // Per-preset cooldowns & default fallback bindings match Options+ 3.10.1050079
        preset.start ( pointer_gesture::PresetKind::app_nav );
        assert ( preset.cooldown_ms ( 1 ) == 100 && preset.cooldown_ms ( 3 ) == 300 );
        preset.start ( pointer_gesture::PresetKind::media );
        assert ( preset.cooldown_ms ( 1 ) == 400 && preset.cooldown_ms ( 3 ) == 0 );
        preset.start ( pointer_gesture::PresetKind::pan );
        assert ( preset.cooldown_ms ( 1 ) == 0 && preset.cooldown_ms ( 3 ) == 0 );

        for (
            const auto kind :
            { pointer_gesture::PresetKind::zoom_rotate,
                pointer_gesture::PresetKind::app_nav,
                pointer_gesture::PresetKind::virtual_desktops,
                pointer_gesture::PresetKind::window_management,
                pointer_gesture::PresetKind::arrange_windows,
                pointer_gesture::PresetKind::pan,
                pointer_gesture::PresetKind::media }
        )
        {
            assert ( !pointer_gesture::preset_token ( kind ).empty () );
            for ( int dir = 0; dir <= 4; ++dir )
            {
                assert ( !pointer_gesture::preset_default_token ( kind, dir ).empty () );
                assert ( preset_fallback_binding ( kind, static_cast<Gesture> ( dir ) ) != nullptr );
            }
        }
        const auto* zr_left = preset_fallback_binding ( pointer_gesture::PresetKind::zoom_rotate, Gesture::left );
        assert ( zr_left && zr_left->actions[ 0 ].operation == Operation::rotate_left );
        const auto* zr_up = preset_fallback_binding ( pointer_gesture::PresetKind::zoom_rotate, Gesture::up );
        assert ( zr_up && zr_up->actions[ 0 ].operation == Operation::zoom_in );
        const auto* zr_down = preset_fallback_binding ( pointer_gesture::PresetKind::zoom_rotate, Gesture::down );
        assert ( zr_down && zr_down->actions[ 0 ].operation == Operation::zoom_out );
    }

    // 5b. Official system macro mapping additions (SWITCH_APPS, LANGUAGE_SWITCH, SHOW_RADIAL_MENU)
    {
        auto has_macro = [] ( std::wstring_view val, std::wstring_view code )
        {
            for ( const auto& m : smart_system::macros )
                if ( m.value == val && m.code == code )
                    return true;
            return false;
        };
        assert ( has_macro ( L"SWITCH_APPS", L"Alt+Tab" ) );
        assert ( has_macro ( L"LANGUAGE_SWITCH", L"Win+Space" ) );
        assert ( has_macro ( L"SHOW_RADIAL_MENU", L"Ring" ) );
    }

    // 6. remap.cpp parser for new official parity actions & universal smooth scroll
    {
        Mappings m;
        assert ( parse_text (
            "[global]\n"
            "scroll.smooth=1\n"
            "scroll.smooth.all=1\n"
            "0052=DateTime(datetime)\n"
            "0053=Widget(spotlight)\n"
            "0056=HostSwitch(2)\n"
            "00C4=ZoomReset\n"
            "00C3=GestureZoomRotate\n"
            "thumb.left=RotateLeft\n"
            "thumb.right=RotateRight\n",
            m
        ) );
        assert ( m.scroll_smooth && *m.scroll_smooth );
        assert ( m.scroll_smooth_all && *m.scroll_smooth_all );
        assert ( ScrollOutput::browser ( L"C:\\Program Files\\BraveSoftware\\Brave-Browser\\Application\\brave.exe" ) );
        assert ( ScrollOutput::browser ( L"C:\\Apps\\Arc\\arc.exe" ) );
        assert ( !ScrollOutput::browser ( L"C:\\Windows\\notepad.exe" ) );
        assert ( m.bindings.size () == 7 );
        assert ( m.bindings[ 0 ].actions[ 0 ].operation == Operation::date_time );
        assert ( m.bindings[ 0 ].actions[ 0 ].text == L"datetime" );
        assert ( m.bindings[ 1 ].actions[ 0 ].operation == Operation::widget );
        assert ( m.bindings[ 1 ].actions[ 0 ].text == L"spotlight" );
        assert ( m.bindings[ 2 ].actions[ 0 ].operation == Operation::host_switch );
        assert ( m.bindings[ 2 ].actions[ 0 ].value == 2 );
        assert ( m.bindings[ 3 ].actions[ 0 ].operation == Operation::zoom_reset );
        assert ( m.bindings[ 4 ].actions[ 0 ].operation == Operation::continuous_preset );
        assert ( m.bindings[ 5 ].actions[ 0 ].operation == Operation::rotate_left );
        assert ( m.bindings[ 6 ].actions[ 0 ].operation == Operation::rotate_right );
    }

    // 7. Official Logi Options+ settings.db JSON parser & DPI scaling
    {
        constexpr const char* sample_json =
            "{\"use_system_theme\":true,\"battery_notify\":{\"level\":\"CRITICAL\"},"
            "\"profile-default\":{\"id\":\"default\"},\"profile-chrome\":{\"id\":\"chrome\"},"
            "\"pointerSpeed\":{\"active\":{\"dpiLevel\":1,\"highResolutionSensorActive\":true,\"value\":0.66}},"
            "\"mouseScrollWheelSettings\":{\"dir\":\"INVERTED\",\"isSmooth\":true,"
            "\"smartshift\":{\"isEnabled\":true,\"mode\":\"RATCHET\",\"sensitivity\":83}},"
            "\"mouseThumbWheelSettings\":{\"dir\":\"STANDARD\",\"isSmooth\":false}}";
        const auto snap = options_plus_import::parse_settings_json ( sample_json );
        assert ( snap.found );
        assert ( snap.profile_count == 2 );
        assert ( snap.use_system_theme && *snap.use_system_theme );
        assert ( snap.battery_notify && *snap.battery_notify );
        assert ( snap.high_res_dpi && *snap.high_res_dpi );
        assert ( snap.pointer_value && *snap.pointer_value > 0.65 );
        assert ( options_plus_import::dpi_from_options_plus ( *snap.pointer_value, true ) == 5350 );
        assert ( snap.scroll_inverted && *snap.scroll_inverted );
        assert ( snap.scroll_smooth && *snap.scroll_smooth );
        assert ( snap.smartshift_enabled && *snap.smartshift_enabled );
        assert ( snap.smartshift_ratchet && *snap.smartshift_ratchet );
        assert ( snap.smartshift_sensitivity && *snap.smartshift_sensitivity == 83 );
        assert ( snap.thumb_inverted && !*snap.thumb_inverted );
        assert ( snap.thumb_smooth && !*snap.thumb_smooth );

        // Decoy string containing key literal must NOT fool parser; macro_count & \uXXXX escapes work.
        constexpr const char* tricky_json = "{\"note\":\"\\\"pointerSpeed\\\":{\\\"value\\\":0.99}\","
                                            "\"macro_infos\":[{\"id\":\"m1\",\"name\":\"\\u4e2d\\u6587\",\"cards\":["
                                            "{\"attribute\":\"MACRO_PLAYBACK\",\"macro\":{\"type\":\"TEXT_BLOCK\","
                                            "\"textBlock\":{\"text\":\"line1\\nline2\"}}}]}],"
                                            "\"pointerSpeed\":{\"highResolutionSensorActive\":true,\"value\":0.6}}";
        const auto            tsnap       = options_plus_import::parse_settings_json ( tricky_json );
        assert ( tsnap.macro_count == 1 );
        assert ( tsnap.pointer_value && *tsnap.pointer_value > 0.59 && *tsnap.pointer_value < 0.61 );

        const auto macro_doc = options_plus_import::parse_macro_json_summary ( tricky_json );
        assert ( macro_doc.valid () && macro_doc.id == "m1" && macro_doc.name == "中文" );
        assert ( macro_doc.cards.size () == 1 && macro_doc.cards[ 0 ].type == "TEXT_BLOCK" );
        assert ( macro_doc.cards[ 0 ].detail == "line1\nline2" );
        const auto exported  = options_plus_import::export_macro_json_document ( macro_doc );
        const auto roundtrip = options_plus_import::parse_macro_json_summary ( exported );
        assert ( roundtrip.valid () && roundtrip.id == "m1" && roundtrip.name == "中文" );
        assert ( roundtrip.cards.size () == 1 && roundtrip.cards[ 0 ].detail == "line1\nline2" );
    }

    // 8. configuration_backup.hpp v1 round-trip compatibility (matches LogiOptionsOpen-backup.ini schema)
    {
        const std::string sample_backup = "# Logi Options Open backup v1\n"
                                          "# setting.dpi=5000\n"
                                          "# setting.smartshift=20\n"
                                          "# setting.ratchet=1\n"
                                          "# setting.hires=1\n"
                                          "# setting.invert=0\n"
                                          "# setting.thumb-invert=0\n"
                                          "# End backup settings\n"
                                          "[global]\n"
                                          "thumb.left = VolumeDown\n"
                                          "thumb.right = VolumeUp\n"
                                          "thumb.speed = 80\n"
                                          "scroll.smooth = 1\n"
                                          "scroll.smooth.all = 0\n"
                                          "[hotkeys]\n"
                                          "[ring]\n"
                                          "[ring/Media]\n";
        const auto        decoded       = loo_backup::decode ( sample_backup );
        assert ( decoded.settings[ 0 ] == 5000 && decoded.settings[ 1 ] == 20 && decoded.settings[ 2 ] == 1 );
        assert ( decoded.settings[ 3 ] == 1 && decoded.settings[ 4 ] == 0 && decoded.settings[ 5 ] == 0 );
        const auto reencoded = loo_backup::encode ( decoded );
        const auto again     = loo_backup::decode ( reencoded );
        assert ( again.settings == decoded.settings && again.mappings == decoded.mappings );
    }

    fs::remove_all ( temp_root, ec );
    return 0;
}
