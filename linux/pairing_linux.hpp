#pragma once

#include "../hidpp.hpp"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace loo_linux::pairing
{

struct ReceiverSlot
{
    unsigned    slot{};
    unsigned    product_id{};
    std::string name;
    std::string serial;
    std::string firmware;
    bool        active{};
};

struct ReceiverInfo
{
    unsigned                  product_id{};
    std::string               kind;
    std::string               firmware;
    std::vector<ReceiverSlot> entries;
};

struct HostSlotInfo
{
    unsigned            slot{};
    bool                current{};
    std::optional<bool> paired;
};

struct BluetoothDevice
{
    std::string address;
    std::string name;
    bool        paired{};
    bool        connected{};
    bool        trusted{};
    std::string icon;
};

struct LaunchPlan
{
    std::string              program;
    std::vector<std::string> args;
    bool                     available () const
    {
        return !program.empty ();
    }
};

inline constexpr std::string_view bolt_guidance_text =
    "Bolt / Easy-Switch 配对指引：按鼠标底部 Easy-Switch 按钮选择通道 1~3，"
    "长按 3 秒至 LED 快速闪烁进入配对模式。蓝牙连接请点击「打开蓝牙配对设置」；"
    "使用 Logi Bolt 接收器配对新设备时可先停止后台，再开启接收器配对锁或使用 Solaar。";

// Pure HID++ 0x0003 parsers (UTF-8, cross-platform).
std::optional<std::string> parse_fw_version_0003 ( std::span<const logi::Byte> data );
std::optional<std::string> parse_serial_unit_id_0003 ( std::span<const logi::Byte> data );

// Pure bluetoothctl text parsers and MAC validation.
bool                         is_valid_mac ( std::string_view mac );
std::vector<BluetoothDevice> parse_bluetoothctl_devices ( std::string_view output );
void                         parse_bluetoothctl_info ( std::string_view output, BluetoothDevice& device );

// Pure desktop launcher selection (injectable executable lookup for testing).
using ExecutableLookup = std::function<bool ( std::string_view program )>;
LaunchPlan select_bluetooth_launcher ( std::string_view desktop_env, const ExecutableLookup& exists = {} );

// Live system & HID++ queries (read-only).
bool                         executable_in_path ( std::string_view program );
std::vector<BluetoothDevice> query_bluetooth_devices ();
bool                         launch_bluetooth_pairing ( std::string& tool_used, std::string& error_out );

struct PairingSnapshot
{
    std::vector<ReceiverInfo>    receivers;
    std::vector<HostSlotInfo>    host_slots;
    std::string                  device_name;
    std::vector<BluetoothDevice> bluetooth;
    std::string                  note;
};

PairingSnapshot collect_pairing_snapshot ( bool query_hid = true );
std::string     pairing_snapshot_json ( const PairingSnapshot& snapshot );
bool            set_receiver_pairing_lock ( bool open, unsigned timeout_seconds, std::string& error_out );

} // namespace loo_linux::pairing
