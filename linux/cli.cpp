#include "agent.hpp"
#include "desktop.hpp"
#include "first_run.hpp"
#include "options_plus_import_linux.hpp"
#include "pairing_linux.hpp"

#include <iostream>
#include <thread>

namespace {
bool consent() {
    if (!loo::notice_required()) return true;
    std::cerr << loo::notice_text << "\n\nRead the notice, then run: logi-cli accept-disclaimer\n";
    return false;
}

std::filesystem::path default_linux_ini_near_exe() {
    std::error_code ec;
    const auto bin = std::filesystem::canonical("/proc/self/exe", ec).parent_path();
    for (const auto& candidate : {bin / "default-linux.ini", bin / "../share/logi-options-open/default-linux.ini"}) {
        if (std::filesystem::is_regular_file(candidate, ec)) return candidate;
    }
    return {};
}

void help() {
    std::cout << "Logi Options Open - experimental Linux backend\n"
        "logi-cli disclaimer | accept-disclaimer | check-disclaimer\n"
        "logi-cli --help | --version\n"
        "logi-cli list | status | status-json | hosts | hosts-json | agent-status | desktop-status\n"
        "logi-cli pairing-status | pairing-json | bluetooth-pair | bolt-pair-open [secs] | bolt-pair-close\n"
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

void populate_hosts_from_ipc(loo_linux::pairing::PairingSnapshot& snap) {
    try {
        const auto hosts_json = loo_linux::transact("hosts-json");
        // Parse minimal JSON array [{"slot":1,"current":true,"paired":true},...]
        std::size_t pos = 0;
        while ((pos = hosts_json.find('{', pos)) != std::string::npos) {
            const auto end = hosts_json.find('}', pos);
            if (end == std::string::npos) break;
            const auto obj = std::string_view(hosts_json).substr(pos, end - pos + 1);
            loo_linux::pairing::HostSlotInfo slot{};
            if (const auto sp = obj.find("\"slot\":"); sp != std::string_view::npos)
                slot.slot = static_cast<unsigned>(std::atoi(obj.data() + sp + 7));
            slot.current = obj.find("\"current\":true") != std::string_view::npos;
            if (obj.find("\"paired\":true") != std::string_view::npos) slot.paired = true;
            else if (obj.find("\"paired\":false") != std::string_view::npos) slot.paired = false;
            if (slot.slot >= 1 && slot.slot <= 3) snap.host_slots.push_back(slot);
            pos = end + 1;
        }
    } catch (...) {
    }
    try {
        const auto st = loo_linux::transact("status-json");
        if (const auto key = st.find("\"device\":\""); key != std::string::npos) {
            const auto start = key + 10;
            const auto end = st.find('"', start);
            if (end != std::string::npos) snap.device_name = st.substr(start, end - start);
        }
    } catch (...) {
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        const std::string command = argc > 1 ? argv[1] : "help";
        if (command == "help" || command == "--help" || command == "-h") {
            help();
            return 0;
        }
        if (command == "--version" || command == "-v") {
            std::cout << "logi-cli 0.1.0-alpha.2 (Linux)\n";
            return 0;
        }
        if (command == "desktop-status") {
            if (argc != 2) throw std::runtime_error("desktop-status takes no arguments");
            loo_linux::Desktop desktop;
            std::cout << desktop.status_json() << '\n';
            return 0;
        }
        if (command == "pairing-status" || command == "pairing-json") {
            if (argc != 2) throw std::runtime_error(command + " takes no arguments");
            const bool daemon_active = loo_linux::running();
            auto snap = loo_linux::pairing::collect_pairing_snapshot(!daemon_active);
            if (daemon_active) populate_hosts_from_ipc(snap);
            std::cout << loo_linux::pairing::pairing_snapshot_json(snap) << '\n';
            return 0;
        }
        if (command == "bluetooth-pair") {
            if (argc != 2) throw std::runtime_error("bluetooth-pair takes no arguments");
            std::string tool, err;
            if (!loo_linux::pairing::launch_bluetooth_pairing(tool, err))
                throw std::runtime_error(err);
            std::cout << "{\"launched\":true,\"tool\":\"" << tool << "\"}\n";
            return 0;
        }
        if (command == "bolt-pair-open" || command == "bolt-pair-close") {
            if (argc > 3) throw std::runtime_error("Usage: logi-cli bolt-pair-open [seconds]");
            if (!consent()) return 2;
            if (loo_linux::running())
                throw std::runtime_error("Stop the running mouse backend before toggling Bolt receiver pairing lock");
            const bool open = (command == "bolt-pair-open");
            const unsigned secs = (open && argc == 3) ? loo_linux::number(argv[2]) : 30u;
            std::string err;
            if (!loo_linux::pairing::set_receiver_pairing_lock(open, secs, err))
                throw std::runtime_error(err);
            std::cout << "{\"pairing_lock\":" << (open ? "true" : "false") << ",\"timeout\":" << (open ? secs : 0u) << "}\n";
            return 0;
        }
        if (command == "import-options-plus") {
            if (argc != 3 && argc != 4)
                throw std::runtime_error("Usage: logi-cli import-options-plus <settings.db|settings.json> [target-mappings.ini]");
            const auto source = std::filesystem::absolute(argv[2]);
            const auto target = std::filesystem::absolute(argc == 4 ? std::filesystem::path(argv[3]) : loo_linux::config_path());
            const auto summary = loo_linux::options_plus::import_file_to_mappings(source, target, default_linux_ini_near_exe());
            std::cout << summary.to_json() << '\n';
            return 0;
        }
        if (command == "disclaimer") {
            std::cout << loo::notice_text << '\n';
            return 0;
        }
        if (command == "accept-disclaimer") {
            if (!loo::accept_notice()) throw std::runtime_error("Cannot persist first-use acknowledgement");
            std::cout << "Acknowledged third-party experimental software notice.\n";
            return 0;
        }
        if (command == "check-disclaimer") return consent() ? 0 : 2;
        if (command == "check-config" || command == "run" || command == "reload") {
            if (argc > 3) throw std::runtime_error("Expected at most one configuration path");
            auto path = std::filesystem::absolute(argc > 2 ? std::filesystem::path(argv[2]) : loo_linux::config_path());
            const auto config = loo_linux::load(path);
            if (command == "check-config") {
                std::cout << "Configuration valid\n";
                return 0;
            }
            if (!consent()) return 2;
            if (command == "run") return loo_linux::run(path);
            std::cout << loo_linux::dispatch("reload " + path.string()) << '\n';
            return 0;
        }
        if (command == "check-actions" || command == "play-actions" || command == "preview-ring") {
            if (argc != 3) throw std::runtime_error("Expected one file path");
            const auto path = std::filesystem::absolute(argv[2]);
            if (command == "check-actions" || command == "play-actions") {
                const auto sequence = loo_linux::load_actions(path);
                if (command == "check-actions") {
                    std::cout << "Action sequence valid: " << sequence.size() << " steps\n";
                    return 0;
                }
            }
            if (!consent()) return 2;
            if (command == "preview-ring") {
                loo_linux::preview_ring(path);
                std::cout << "{\"launched\":true}\n";
                return 0;
            }
            std::cout << loo_linux::dispatch("play-actions " + path.string()) << '\n';
            return 0;
        }
        const bool mutation = command == "set" || command == "switch-host";
        if (mutation && !consent()) return 2;
        if (command == "set") {
            if (argc != 4) throw std::runtime_error("Usage: logi-cli set NAME VALUE");
            const auto value = loo_linux::number(argv[3]);
            std::cout << loo_linux::dispatch("set " + std::string(argv[2]) + " " + std::to_string(value)) << '\n';
            return 0;
        }
        if (command == "switch-host") {
            if (argc != 3) throw std::runtime_error("Usage: logi-cli switch-host SLOT");
            std::cout << loo_linux::dispatch("switch-host " + std::to_string(loo_linux::number(argv[2]))) << '\n';
            return 0;
        }
        if (command != "list" && command != "status" && command != "status-json" &&
            command != "hosts" && command != "hosts-json" && command != "recover-input" &&
            command != "stop" && command != "agent-status" && command != "agent-json")
            throw std::runtime_error("Unknown or unsupported Linux command: " + command);
        if (argc != 2) throw std::runtime_error("Unexpected command arguments");
        const auto result = loo_linux::dispatch(command);
        if (command == "stop" || command == "recover-input") {
            for (unsigned n = 0; n < 100 && loo_linux::running(); ++n)
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            if (loo_linux::running())
                throw std::runtime_error("Daemon acknowledged shutdown but has not released device ownership");
        }
        std::cout << result << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
