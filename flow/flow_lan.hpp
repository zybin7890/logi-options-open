#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

namespace loo_flow
{

enum class Edge
{
    left,
    right,
    top,
    bottom
};

inline std::string_view edge_name ( Edge edge )
{
    switch ( edge )
    {
    case Edge::left:
        return "left";
    case Edge::right:
        return "right";
    case Edge::top:
        return "top";
    case Edge::bottom:
        return "bottom";
    }
    return "right";
}

inline Edge parse_edge ( std::string_view text )
{
    if ( text == "left" )
        return Edge::left;
    if ( text == "top" )
        return Edge::top;
    if ( text == "bottom" )
        return Edge::bottom;
    return Edge::right;
}

struct Point
{
    int x{};
    int y{};
};

struct Rect
{
    int left{};
    int top{};
    int right{};
    int bottom{};
};

struct PeerConfig
{
    std::string id;
    std::string name;
    std::string host;
    unsigned    port{ 59835 };
    Edge        edge{ Edge::right };
    unsigned    host_slot{ 2 };
    unsigned    screen_width{ 1920 };
    unsigned    screen_height{ 1080 };
};

struct DiscoveredPeer
{
    std::string   id;
    std::string   name;
    std::string   host;
    unsigned      port{ 59835 };
    unsigned      screen_width{ 1920 };
    unsigned      screen_height{ 1080 };
    std::uint64_t last_seen_ms{};
};

struct EdgeEvent
{
    std::string peer_id;
    std::string peer_name;
    Edge        incoming_edge{ Edge::left };
    double      normalized_axis{ 0.5 };
    unsigned    target_slot{ 2 };
    std::string clipboard_utf8;
};

struct EdgeMatch
{
    std::size_t peer_index{};
    Edge        edge{ Edge::right };
    double      normalized_axis{ 0.5 };
    unsigned    target_slot{ 2 };
};

// Pure deterministic edge detector and arrival coordinate mapper.
std::optional<EdgeMatch> evaluate_edge_hit (
    Point                          cursor,
    const Rect&                    bounds,
    const std::vector<PeerConfig>& peers,
    bool                           hold_ctrl,
    bool                           ctrl_down,
    bool                           corner_deadzone
);

Point map_arrival_cursor ( const Rect& bounds, Edge incoming_edge, double normalized_axis, int inset_px = 6 );

std::string hmac_sha256_hex ( std::string_view key, std::string_view payload );
std::string local_computer_name_utf8 ();

class Controller
{
public:
    struct Callbacks
    {
        std::function<void ( const EdgeEvent& )>      on_edge_enter;
        std::function<void ( const std::string& )>    on_clipboard;
        std::function<void ( const DiscoveredPeer& )> on_discovered;
    };

    Controller () = default;
    ~Controller ();

    Controller ( const Controller& )            = delete;
    Controller& operator= ( const Controller& ) = delete;

    bool start (
        unsigned    tcp_port,
        std::string pin_utf8,
        std::string local_id,
        std::string local_name,
        unsigned    screen_w,
        unsigned    screen_h,
        Callbacks   callbacks            = {},
        bool        enable_udp_discovery = false,
        unsigned    udp_port             = 59836,
        std::string bind_address         = "0.0.0.0"
    );
    void stop ();

    bool running () const
    {
        return running_.load ();
    }
    unsigned bound_port () const
    {
        return bound_port_.load ();
    }
    unsigned bound_udp_port () const
    {
        return bound_udp_port_.load ();
    }
    std::vector<DiscoveredPeer> discovered_peers () const;

    bool send_edge_switch (
        const PeerConfig& peer,
        double            normalized_axis,
        std::string_view  clipboard_utf8,
        std::string_view  pin_override = {},
        unsigned          timeout_ms   = 1200
    );

    bool send_clipboard (
        const PeerConfig& peer,
        std::string_view  clipboard_utf8,
        std::string_view  pin_override = {},
        unsigned          timeout_ms   = 1000
    );

    bool ping_peer (
        std::string_view host,
        unsigned         port,
        std::string_view pin_override = {},
        unsigned         timeout_ms   = 800
    );

    bool broadcast_presence ( unsigned udp_port = 59836, std::string_view target_address = "255.255.255.255" );

private:
    void server_loop ();
    void discovery_loop ();
    void handle_client ( int client_fd );
    bool accept_nonce ( std::string_view nonce );
    bool send_packet (
        std::string_view host,
        unsigned         port,
        std::string_view message_body,
        std::string_view pin_override,
        unsigned         timeout_ms,
        std::string*     reply_out = nullptr
    );

    std::atomic<bool>               running_{ false };
    std::atomic<unsigned>           bound_port_{ 0 };
    std::atomic<unsigned>           bound_udp_port_{ 0 };
    int                             listen_fd_{ -1 };
    int                             udp_fd_{ -1 };
    int                             wake_pipe_[ 2 ]{ -1, -1 };
    std::string                     pin_;
    std::string                     local_id_;
    std::string                     local_name_;
    unsigned                        screen_w_{ 1920 };
    unsigned                        screen_h_{ 1080 };
    Callbacks                       callbacks_;
    std::thread                     accept_thread_;
    std::thread                     discovery_thread_;
    mutable std::mutex              mutex_;
    std::vector<DiscoveredPeer>     peers_;
    std::mutex                      nonce_mutex_;
    std::deque<std::string>         recent_nonce_order_;
    std::unordered_set<std::string> recent_nonces_;
#ifdef _WIN32
    void* win_impl_{ nullptr };
#endif
};

} // namespace loo_flow
