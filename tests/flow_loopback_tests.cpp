#include "../flow/flow_lan.hpp"
#include "../flow/sha256.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
void require ( bool ok, const char* msg )
{
    if ( !ok )
        throw std::runtime_error ( msg );
}

template <class F>
bool wait_until ( F pred, unsigned timeout_ms = 3000 )
{
    const auto deadline = std::chrono::steady_clock::now () + std::chrono::milliseconds ( timeout_ms );
    while ( std::chrono::steady_clock::now () < deadline )
    {
        if ( pred () )
            return true;
        std::this_thread::sleep_for ( std::chrono::milliseconds ( 15 ) );
    }
    return pred ();
}
} // namespace

int main ()
{
    try
    {
        // 1. Known-answer SHA-256 and RFC 4231 HMAC-SHA256 vectors.
        require (
            loo_flow::crypto::sha256_hex ( "abc" )
                == "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD",
            "SHA-256('abc') vector mismatch"
        );
        require (
            loo_flow::hmac_sha256_hex ( "Jefe", "what do ya want for nothing?" )
                == "5BDCC146BF60754E6A042426089575C75A003F089D2739839DEC58B964EC3843",
            "HMAC-SHA256 RFC 4231 TC2 vector mismatch"
        );
        require (
            loo_flow::hmac_sha256_hex ( "LOGI2026", "hello-flow" )
                != loo_flow::hmac_sha256_hex ( "OTHERPIN", "hello-flow" ),
            "HMAC key isolation failed"
        );

        // 2. Deterministic edge detection & arrival mapping.
        const loo_flow::Rect                    desk{ 0, 0, 1920, 1080 };
        const std::vector<loo_flow::PeerConfig> peers{
            { "p1", "PeerOne", "127.0.0.1", 59835, loo_flow::Edge::right, 2, 1920, 1080 }
        };
        require (
            !loo_flow::evaluate_edge_hit ( { 1919, 5 }, desk, peers, false, false, true ).has_value (),
            "Corner deadzone failed to block corner hit"
        );
        require (
            !loo_flow::evaluate_edge_hit ( { 1919, 540 }, desk, peers, true, false, true ).has_value (),
            "Hold-Ctrl guard failed to block unheld hit"
        );
        const auto hit = loo_flow::evaluate_edge_hit ( { 1919, 540 }, desk, peers, true, true, true );
        require (
            hit && hit->peer_index == 0 && hit->edge == loo_flow::Edge::right && hit->normalized_axis > 0.48
                && hit->normalized_axis < 0.52,
            "Valid right-edge hit failed"
        );
        const auto arrived = loo_flow::map_arrival_cursor ( desk, loo_flow::Edge::left, 0.5 );
        require ( arrived.x == 6 && arrived.y >= 530 && arrived.y <= 550, "Arrival cursor mapping failed" );

        // 3. Dual-instance 127.0.0.1 loopback TCP + UDP discovery + Unicode clipboard.
        loo_flow::Controller node_a;
        loo_flow::Controller node_b;

        std::atomic<bool> edge_received{ false };
        std::atomic<bool> clip_received_on_a{ false };
        std::atomic<bool> discovered_b_on_a{ false };
        std::string       edge_clip;
        std::string       clip_on_a;

        loo_flow::Controller::Callbacks cb_a;
        cb_a.on_clipboard = [ & ] ( const std::string& text )
        {
            clip_on_a = text;
            clip_received_on_a.store ( true );
        };
        cb_a.on_discovered = [ & ] ( const loo_flow::DiscoveredPeer& p )
        {
            if ( p.id == "node-b" )
                discovered_b_on_a.store ( true );
        };

        loo_flow::Controller::Callbacks cb_b;
        cb_b.on_edge_enter = [ & ] ( const loo_flow::EdgeEvent& ev )
        {
            if ( ev.peer_id == "node-a" && ev.incoming_edge == loo_flow::Edge::left && ev.target_slot == 2 )
            {
                edge_clip = ev.clipboard_utf8;
                edge_received.store ( true );
            }
        };

        require (
            node_a.start (
                0,
                "PIN-TEST-2026",
                "node-a",
                "NodeA-主机",
                1920,
                1080,
                std::move ( cb_a ),
                true,
                0,
                "127.0.0.1"
            ),
            "Failed to start node A"
        );
        require (
            node_b.start (
                0,
                "PIN-TEST-2026",
                "node-b",
                "NodeB-主机",
                2560,
                1440,
                std::move ( cb_b ),
                true,
                0,
                "127.0.0.1"
            ),
            "Failed to start node B"
        );

        const unsigned port_a = node_a.bound_port ();
        const unsigned port_b = node_b.bound_port ();
        const unsigned udp_a  = node_a.bound_udp_port ();
        require ( port_a != 0 && port_b != 0 && udp_a != 0, "Ephemeral ports missing" );

        // UDP discovery loopback: B broadcasts to A's loopback UDP port.
        require ( node_b.broadcast_presence ( udp_a, "127.0.0.1" ), "Loopback UDP broadcast failed" );
        require (
            wait_until (
                [ & ]
                {
                    return discovered_b_on_a.load ();
                }
            ),
            "Node A did not discover Node B over 127.0.0.1 UDP"
        );
        const auto peers_a = node_a.discovered_peers ();
        require (
            peers_a.size () == 1 && peers_a[ 0 ].id == "node-b" && peers_a[ 0 ].name == "NodeB-主机"
                && peers_a[ 0 ].port == port_b && peers_a[ 0 ].screen_width == 2560
                && peers_a[ 0 ].screen_height == 1440,
            "Discovered peer metadata mismatch"
        );

        // Ping and wrong-PIN rejection.
        require ( node_a.ping_peer ( "127.0.0.1", port_b, "PIN-TEST-2026", 1000 ), "Valid PIN ping failed" );
        require ( !node_a.ping_peer ( "127.0.0.1", port_b, "WRONG-PIN", 800 ), "Wrong PIN was unexpectedly accepted" );

        // EDGE switch + Unicode clipboard from A -> B.
        loo_flow::PeerConfig cfg_b{ "node-b", "NodeB-主机", "127.0.0.1", port_b, loo_flow::Edge::right, 2, 2560, 1440 };
        require (
            node_a.send_edge_switch ( cfg_b, 0.5, "ClipPayload-中文", "PIN-TEST-2026", 1000 ),
            "send_edge_switch failed"
        );
        require (
            wait_until (
                [ & ]
                {
                    return edge_received.load ();
                }
            ),
            "Node B did not receive EDGE event"
        );
        require ( edge_clip == "ClipPayload-中文", "EDGE Unicode clipboard payload mismatch" );

        // CLIP sync from B -> A.
        loo_flow::PeerConfig cfg_a{ "node-a", "NodeA-主机", "127.0.0.1", port_a, loo_flow::Edge::left, 1, 1920, 1080 };
        require (
            node_b.send_clipboard ( cfg_a, "ReplyClip-同步测试\nLine2", "PIN-TEST-2026", 1000 ),
            "send_clipboard failed"
        );
        require (
            wait_until (
                [ & ]
                {
                    return clip_received_on_a.load ();
                }
            ),
            "Node A did not receive CLIP event"
        );
        require ( clip_on_a == "ReplyClip-同步测试\nLine2", "CLIP payload mismatch" );

        node_a.stop ();
        node_b.stop ();
        require ( !node_a.running () && !node_b.running (), "Controllers did not stop cleanly" );
        std::cout << "PASS: Flow SHA-256/HMAC vectors, edge logic, and 127.0.0.1 dual-instance loopback discovery + "
                     "clipboard sync.\n";
        return 0;
    }
    catch ( const std::exception& e )
    {
        std::cerr << e.what () << '\n';
        return 1;
    }
}
