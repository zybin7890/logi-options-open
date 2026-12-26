#include "flow_lan.hpp"

#include "sha256.hpp"

#ifndef _WIN32
#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

namespace loo_flow
{
namespace
{

constexpr std::size_t kMaxFrameBytes         = 2 * 1024 * 1024;
constexpr std::size_t kMaxClipboardUtf8Bytes = 900 * 1024;
constexpr std::size_t kMaxDiscoveredPeers    = 64;
constexpr std::size_t kMaxRecentNonces       = 1024;

std::optional<double> parse_unit_double ( std::string_view text )
{
    if ( text.empty () || text.size () > 32 )
        return std::nullopt;
    std::string  s ( text );
    char*        end = nullptr;
    const double v   = std::strtod ( s.c_str (), &end );
    if ( !end || end != s.c_str () + s.size () || !std::isfinite ( v ) )
        return std::nullopt;
    return std::clamp ( v, 0.0, 1.0 );
}

std::optional<unsigned> parse_bounded_uint ( std::string_view text, unsigned min_v, unsigned max_v )
{
    if ( text.empty () || text.size () > 10 )
        return std::nullopt;
    unsigned long long val = 0;
    for ( char c : text )
    {
        if ( c < '0' || c > '9' )
            return std::nullopt;
        val = val * 10 + static_cast<unsigned> ( c - '0' );
        if ( val > max_v )
            return std::nullopt;
    }
    if ( val < min_v )
        return std::nullopt;
    return static_cast<unsigned> ( val );
}

std::optional<std::string> hex_decode ( std::string_view text )
{
    if ( text.size () % 2 != 0 )
        return std::nullopt;
    auto val = [] ( char c ) -> int
    {
        if ( c >= '0' && c <= '9' )
            return c - '0';
        if ( c >= 'A' && c <= 'F' )
            return c - 'A' + 10;
        if ( c >= 'a' && c <= 'f' )
            return c - 'a' + 10;
        return -1;
    };
    std::string out;
    out.reserve ( text.size () / 2 );
    for ( std::size_t i = 0; i < text.size (); i += 2 )
    {
        const int hi = val ( text[ i ] ), lo = val ( text[ i + 1 ] );
        if ( hi < 0 || lo < 0 )
            return std::nullopt;
        out.push_back ( static_cast<char> ( ( hi << 4 ) | lo ) );
    }
    return out;
}

Edge opposite_edge ( Edge edge )
{
    switch ( edge )
    {
    case Edge::left:
        return Edge::right;
    case Edge::right:
        return Edge::left;
    case Edge::top:
        return Edge::bottom;
    case Edge::bottom:
        return Edge::top;
    }
    return Edge::left;
}

void set_socket_timeouts ( int fd, unsigned timeout_ms )
{
    timeval tv{};
    tv.tv_sec  = static_cast<time_t> ( timeout_ms / 1000 );
    tv.tv_usec = static_cast<suseconds_t> ( ( timeout_ms % 1000 ) * 1000 );
    setsockopt ( fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof ( tv ) );
    setsockopt ( fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof ( tv ) );
}

int connect_host ( std::string_view host, unsigned port, unsigned timeout_ms )
{
    const std::string host_str ( host );
    const std::string port_str = std::to_string ( port );
    addrinfo          hints{};
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* list    = nullptr;
    if ( getaddrinfo ( host_str.c_str (), port_str.c_str (), &hints, &list ) != 0 || !list )
        return -1;
    int result = -1;
    for ( addrinfo* p = list; p; p = p->ai_next )
    {
        int fd = ::socket ( p->ai_family, p->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, p->ai_protocol );
        if ( fd < 0 )
            continue;
        int rc = ::connect ( fd, p->ai_addr, p->ai_addrlen );
        if ( rc < 0 && errno == EINPROGRESS )
        {
            pollfd pfd{ fd, POLLOUT, 0 };
            if ( poll ( &pfd, 1, static_cast<int> ( timeout_ms ) ) > 0 )
            {
                int       so_err = 0;
                socklen_t len    = sizeof ( so_err );
                if ( getsockopt ( fd, SOL_SOCKET, SO_ERROR, &so_err, &len ) == 0 && so_err == 0 )
                    rc = 0;
            }
        }
        if ( rc == 0 )
        {
            const int flags = fcntl ( fd, F_GETFL, 0 );
            if ( flags >= 0 )
                fcntl ( fd, F_SETFL, flags & ~O_NONBLOCK );
            set_socket_timeouts ( fd, timeout_ms );
            result = fd;
            break;
        }
        ::close ( fd );
    }
    freeaddrinfo ( list );
    return result;
}

bool send_all ( int fd, std::string_view data )
{
    std::size_t sent = 0;
    while ( sent < data.size () )
    {
        const std::size_t chunk = std::min<std::size_t> ( data.size () - sent, 65536 );
        const ssize_t     n     = ::send ( fd, data.data () + sent, chunk, MSG_NOSIGNAL );
        if ( n < 0 )
        {
            if ( errno == EINTR )
                continue;
            return false;
        }
        if ( n == 0 )
            return false;
        sent += static_cast<std::size_t> ( n );
    }
    return true;
}

std::optional<std::string> recv_line ( int fd, std::size_t max_bytes = kMaxFrameBytes )
{
    std::string            line;
    std::array<char, 4096> buf{};
    while ( line.size () < max_bytes )
    {
        const std::size_t room = std::min ( buf.size (), max_bytes - line.size () );
        const ssize_t     n    = ::recv ( fd, buf.data (), room, 0 );
        if ( n < 0 )
        {
            if ( errno == EINTR )
                continue;
            return std::nullopt;
        }
        if ( n == 0 )
            return std::nullopt;
        for ( ssize_t i = 0; i < n; ++i )
        {
            const char ch = buf[ static_cast<std::size_t> ( i ) ];
            if ( ch == '\n' )
                return line;
            if ( ch != '\r' )
                line.push_back ( ch );
        }
    }
    return std::nullopt;
}

std::string build_nonce ()
{
    std::uint64_t r[ 2 ]{};
    std::ifstream urand ( "/dev/urandom", std::ios::binary );
    if ( urand )
        urand.read ( reinterpret_cast<char*> ( r ), sizeof ( r ) );
    if ( r[ 0 ] == 0 && r[ 1 ] == 0 )
    {
        const auto now = static_cast<std::uint64_t> ( std::chrono::steady_clock::now ().time_since_epoch ().count () );
        r[ 0 ]         = now;
        r[ 1 ]         = now ^ 0x9E3779B97F4A7C15ULL;
    }
    char buf[ 33 ]{};
    std::snprintf (
        buf,
        sizeof ( buf ),
        "%016llX%016llX",
        static_cast<unsigned long long> ( r[ 0 ] ),
        static_cast<unsigned long long> ( r[ 1 ] )
    );
    return buf;
}

std::uint64_t monotonic_ms ()
{
    return static_cast<std::uint64_t> (
        std::chrono::duration_cast<std::chrono::milliseconds> ( std::chrono::steady_clock::now ().time_since_epoch () )
            .count ()
    );
}

} // namespace

std::optional<EdgeMatch> evaluate_edge_hit (
    Point                          cursor,
    const Rect&                    bounds,
    const std::vector<PeerConfig>& peers,
    bool                           hold_ctrl,
    bool                           ctrl_down,
    bool                           corner_deadzone
)
{
    if ( peers.empty () )
        return std::nullopt;
    if ( hold_ctrl && !ctrl_down )
        return std::nullopt;
    const int width  = bounds.right - bounds.left;
    const int height = bounds.bottom - bounds.top;
    if ( width < 64 || height < 64 )
        return std::nullopt;

    const int           dead   = corner_deadzone ? std::clamp ( std::min ( width, height ) / 14, 24, 96 ) : 0;
    const int           margin = 2;
    std::optional<Edge> hit;
    double              norm = 0.5;
    if ( cursor.x <= bounds.left + margin )
    {
        if ( cursor.y < bounds.top + dead || cursor.y > bounds.bottom - dead )
            return std::nullopt;
        hit  = Edge::left;
        norm = static_cast<double> ( cursor.y - bounds.top ) / static_cast<double> ( height );
    }
    else if ( cursor.x >= bounds.right - 1 - margin )
    {
        if ( cursor.y < bounds.top + dead || cursor.y > bounds.bottom - dead )
            return std::nullopt;
        hit  = Edge::right;
        norm = static_cast<double> ( cursor.y - bounds.top ) / static_cast<double> ( height );
    }
    else if ( cursor.y <= bounds.top + margin )
    {
        if ( cursor.x < bounds.left + dead || cursor.x > bounds.right - dead )
            return std::nullopt;
        hit  = Edge::top;
        norm = static_cast<double> ( cursor.x - bounds.left ) / static_cast<double> ( width );
    }
    else if ( cursor.y >= bounds.bottom - 1 - margin )
    {
        if ( cursor.x < bounds.left + dead || cursor.x > bounds.right - dead )
            return std::nullopt;
        hit  = Edge::bottom;
        norm = static_cast<double> ( cursor.x - bounds.left ) / static_cast<double> ( width );
    }
    if ( !hit )
        return std::nullopt;
    norm = std::clamp ( norm, 0.0, 1.0 );
    for ( std::size_t i = 0; i < peers.size (); ++i )
    {
        if ( peers[ i ].edge == *hit )
            return EdgeMatch{ i, *hit, norm, peers[ i ].host_slot };
    }
    return std::nullopt;
}

Point map_arrival_cursor ( const Rect& bounds, Edge incoming_edge, double normalized_axis, int inset_px )
{
    const double t      = std::clamp ( normalized_axis, 0.0, 1.0 );
    const int    width  = std::max ( 1, bounds.right - bounds.left );
    const int    height = std::max ( 1, bounds.bottom - bounds.top );
    const int    inset  = std::max ( 2, inset_px );
    switch ( incoming_edge )
    {
    case Edge::left:
        return { bounds.left + inset, bounds.top + static_cast<int> ( t * ( height - 1 ) ) };
    case Edge::right:
        return { bounds.right - inset, bounds.top + static_cast<int> ( t * ( height - 1 ) ) };
    case Edge::top:
        return { bounds.left + static_cast<int> ( t * ( width - 1 ) ), bounds.top + inset };
    case Edge::bottom:
        return { bounds.left + static_cast<int> ( t * ( width - 1 ) ), bounds.bottom - inset };
    }
    return { bounds.left + inset, bounds.top + inset };
}

std::string hmac_sha256_hex ( std::string_view key, std::string_view payload )
{
    return crypto::hmac_sha256_hex ( key, payload );
}

std::string local_computer_name_utf8 ()
{
    char buf[ 256 ]{};
    if ( gethostname ( buf, sizeof ( buf ) - 1 ) == 0 && buf[ 0 ] != '\0' )
        return std::string ( buf );
    return "Linux-PC";
}

Controller::~Controller ()
{
    stop ();
}

bool Controller::start (
    unsigned    tcp_port,
    std::string pin_utf8,
    std::string local_id,
    std::string local_name,
    unsigned    screen_w,
    unsigned    screen_h,
    Callbacks   callbacks,
    bool        enable_udp_discovery,
    unsigned    udp_port,
    std::string bind_address
)
{
    stop ();
    if ( pin_utf8.empty () )
        return false;
    if ( pipe2 ( wake_pipe_, O_CLOEXEC | O_NONBLOCK ) < 0 )
        return false;

    pin_        = std::move ( pin_utf8 );
    local_id_   = std::move ( local_id );
    local_name_ = std::move ( local_name );
    screen_w_   = screen_w;
    screen_h_   = screen_h;
    callbacks_  = std::move ( callbacks );
    {
        std::lock_guard lock ( mutex_ );
        peers_.clear ();
    }
    {
        std::lock_guard lock ( nonce_mutex_ );
        recent_nonce_order_.clear ();
        recent_nonces_.clear ();
    }

    const int ls = ::socket ( AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP );
    if ( ls < 0 )
    {
        stop ();
        return false;
    }
    int reuse = 1;
    setsockopt ( ls, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof ( reuse ) );
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons ( static_cast<std::uint16_t> ( tcp_port ) );
    if ( inet_pton ( AF_INET, bind_address.c_str (), &addr.sin_addr ) != 1 )
        addr.sin_addr.s_addr = htonl ( INADDR_ANY );
    if ( ::bind ( ls, reinterpret_cast<const sockaddr*> ( &addr ), sizeof ( addr ) ) < 0 || ::listen ( ls, 16 ) < 0 )
    {
        ::close ( ls );
        stop ();
        return false;
    }
    sockaddr_in actual{};
    socklen_t   actual_len = sizeof ( actual );
    if ( getsockname ( ls, reinterpret_cast<sockaddr*> ( &actual ), &actual_len ) == 0 )
        bound_port_.store ( ntohs ( actual.sin_port ) );
    else
        bound_port_.store ( tcp_port );

    listen_fd_ = ls;

    if ( enable_udp_discovery )
    {
        const int us = ::socket ( AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP );
        if ( us >= 0 )
        {
            int opt = 1;
            setsockopt ( us, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof ( opt ) );
            setsockopt ( us, SOL_SOCKET, SO_BROADCAST, &opt, sizeof ( opt ) );
            sockaddr_in uaddr{};
            uaddr.sin_family = AF_INET;
            uaddr.sin_port   = htons ( static_cast<std::uint16_t> ( udp_port ) );
            if ( inet_pton ( AF_INET, bind_address.c_str (), &uaddr.sin_addr ) != 1 )
                uaddr.sin_addr.s_addr = htonl ( INADDR_ANY );
            if ( ::bind ( us, reinterpret_cast<const sockaddr*> ( &uaddr ), sizeof ( uaddr ) ) == 0 )
            {
                sockaddr_in uactual{};
                socklen_t   ulen = sizeof ( uactual );
                if ( getsockname ( us, reinterpret_cast<sockaddr*> ( &uactual ), &ulen ) == 0 )
                    bound_udp_port_.store ( ntohs ( uactual.sin_port ) );
                else
                    bound_udp_port_.store ( udp_port );
                udp_fd_ = us;
            }
            else
            {
                ::close ( us );
                ::close ( ls );
                listen_fd_ = -1;
                stop ();
                return false;
            }
        }
    }

    running_.store ( true );
    accept_thread_ = std::thread ( &Controller::server_loop, this );
    if ( udp_fd_ >= 0 )
        discovery_thread_ = std::thread ( &Controller::discovery_loop, this );
    return true;
}

void Controller::stop ()
{
    running_.store ( false );
    if ( wake_pipe_[ 1 ] >= 0 )
    {
        const char b       = 'x';
        const auto written = ::write ( wake_pipe_[ 1 ], &b, 1 );
        static_cast<void> ( written );
    }
    if ( accept_thread_.joinable () )
        accept_thread_.join ();
    if ( discovery_thread_.joinable () )
        discovery_thread_.join ();
    if ( listen_fd_ >= 0 )
    {
        ::close ( listen_fd_ );
        listen_fd_ = -1;
    }
    if ( udp_fd_ >= 0 )
    {
        ::close ( udp_fd_ );
        udp_fd_ = -1;
    }
    if ( wake_pipe_[ 0 ] >= 0 )
    {
        ::close ( wake_pipe_[ 0 ] );
        wake_pipe_[ 0 ] = -1;
    }
    if ( wake_pipe_[ 1 ] >= 0 )
    {
        ::close ( wake_pipe_[ 1 ] );
        wake_pipe_[ 1 ] = -1;
    }
    bound_port_.store ( 0 );
    bound_udp_port_.store ( 0 );
}

std::vector<DiscoveredPeer> Controller::discovered_peers () const
{
    std::lock_guard lock ( mutex_ );
    return peers_;
}

bool Controller::accept_nonce ( std::string_view nonce )
{
    if ( nonce.empty () || nonce.size () > 128 )
        return false;
    std::lock_guard lock ( nonce_mutex_ );
    std::string     key ( nonce );
    if ( recent_nonces_.contains ( key ) )
        return false;
    recent_nonces_.insert ( key );
    recent_nonce_order_.push_back ( std::move ( key ) );
    while ( recent_nonce_order_.size () > kMaxRecentNonces )
    {
        recent_nonces_.erase ( recent_nonce_order_.front () );
        recent_nonce_order_.pop_front ();
    }
    return true;
}

void Controller::server_loop ()
{
    while ( running_.load () )
    {
        pollfd    fds[ 2 ]{ { listen_fd_, POLLIN, 0 }, { wake_pipe_[ 0 ], POLLIN, 0 } };
        const int rc = ::poll ( fds, 2, 250 );
        if ( rc < 0 )
        {
            if ( errno == EINTR )
                continue;
            break;
        }
        if ( !running_.load () || ( fds[ 1 ].revents & POLLIN ) )
            break;
        if ( fds[ 0 ].revents & POLLIN )
        {
            for ( ;; )
            {
                sockaddr_in client_addr{};
                socklen_t   len = sizeof ( client_addr );
                const int   client =
                    ::accept4 ( listen_fd_, reinterpret_cast<sockaddr*> ( &client_addr ), &len, SOCK_CLOEXEC );
                if ( client < 0 )
                    break;
                set_socket_timeouts ( client, 2000 );
                handle_client ( client );
            }
        }
    }
}

void Controller::handle_client ( int client_fd )
{
    const auto line = recv_line ( client_fd );
    if ( !line )
    {
        ::close ( client_fd );
        return;
    }
    const auto sep1 = line->find ( '|' );
    const auto sep2 = ( sep1 == std::string::npos ) ? std::string::npos : line->find ( '|', sep1 + 1 );
    if ( sep1 == std::string::npos || sep2 == std::string::npos )
    {
        send_all ( client_fd, "ERR FORMAT\n" );
        ::close ( client_fd );
        return;
    }
    const auto mac          = std::string_view ( *line ).substr ( 0, sep1 );
    const auto nonce        = std::string_view ( *line ).substr ( sep1 + 1, sep2 - sep1 - 1 );
    const auto body         = std::string_view ( *line ).substr ( sep2 + 1 );
    const auto expected_mac = hmac_sha256_hex ( pin_, std::string ( nonce ) + "|" + std::string ( body ) );
    if ( expected_mac.empty () || !crypto::constant_time_equal ( mac, expected_mac ) )
    {
        send_all ( client_fd, "ERR AUTH\n" );
        ::close ( client_fd );
        return;
    }
    if ( !accept_nonce ( nonce ) )
    {
        send_all ( client_fd, "ERR REPLAY\n" );
        ::close ( client_fd );
        return;
    }

    std::istringstream parts{ std::string ( body ) };
    std::string        cmd;
    parts >> cmd;
    if ( cmd == "PING" )
    {
        send_all ( client_fd, "OK PONG " + local_id_ + "\n" );
    }
    else if ( cmd == "EDGE" )
    {
        std::string peer_id, peer_name_hex, edge_str, slot_str, norm_str, clip_hex;
        if ( !( parts >> peer_id >> peer_name_hex >> edge_str >> slot_str >> norm_str ) )
        {
            send_all ( client_fd, "ERR FORMAT\n" );
            ::close ( client_fd );
            return;
        }
        parts >> clip_hex;
        const auto slot = parse_bounded_uint ( slot_str, 1, 16 );
        const auto norm = parse_unit_double ( norm_str );
        if ( peer_id.empty () || peer_id.size () > 128 || !slot || !norm )
        {
            send_all ( client_fd, "ERR FORMAT\n" );
            ::close ( client_fd );
            return;
        }
        EdgeEvent ev;
        ev.peer_id         = std::move ( peer_id );
        ev.peer_name       = hex_decode ( peer_name_hex ).value_or ( ev.peer_id );
        ev.incoming_edge   = opposite_edge ( parse_edge ( edge_str ) );
        ev.target_slot     = *slot;
        ev.normalized_axis = *norm;
        if ( !clip_hex.empty () && clip_hex != "-" )
        {
            const auto decoded_clip = hex_decode ( clip_hex );
            if ( !decoded_clip )
            {
                send_all ( client_fd, "ERR FORMAT\n" );
                ::close ( client_fd );
                return;
            }
            ev.clipboard_utf8 = *decoded_clip;
        }
        send_all ( client_fd, "OK EDGE\n" );
        if ( callbacks_.on_edge_enter )
            callbacks_.on_edge_enter ( ev );
    }
    else if ( cmd == "CLIP" )
    {
        std::string clip_hex;
        parts >> clip_hex;
        std::string text;
        if ( !clip_hex.empty () && clip_hex != "-" )
        {
            const auto decoded_clip = hex_decode ( clip_hex );
            if ( !decoded_clip )
            {
                send_all ( client_fd, "ERR FORMAT\n" );
                ::close ( client_fd );
                return;
            }
            text = *decoded_clip;
        }
        send_all ( client_fd, "OK CLIP\n" );
        if ( callbacks_.on_clipboard )
            callbacks_.on_clipboard ( text );
    }
    else
    {
        send_all ( client_fd, "ERR CMD\n" );
    }
    ::close ( client_fd );
}

void Controller::discovery_loop ()
{
    std::array<char, 1024> buf{};
    while ( running_.load () )
    {
        pollfd    fds[ 2 ]{ { udp_fd_, POLLIN, 0 }, { wake_pipe_[ 0 ], POLLIN, 0 } };
        const int rc = ::poll ( fds, 2, 250 );
        if ( rc < 0 )
        {
            if ( errno == EINTR )
                continue;
            break;
        }
        if ( !running_.load () || ( fds[ 1 ].revents & POLLIN ) )
            break;
        if ( !( fds[ 0 ].revents & POLLIN ) )
            continue;

        for ( ;; )
        {
            sockaddr_in   from{};
            socklen_t     from_len = sizeof ( from );
            const ssize_t n        = ::recvfrom (
                udp_fd_,
                buf.data (),
                buf.size () - 1,
                0,
                reinterpret_cast<sockaddr*> ( &from ),
                &from_len
            );
            if ( n <= 0 )
                break;
            buf[ static_cast<std::size_t> ( n ) ] = '\0';
            std::istringstream ss ( buf.data () );
            std::string        tag, id, name_hex, port_str, w_str, h_str;
            if ( !( ss >> tag >> id >> name_hex >> port_str >> w_str >> h_str ) || tag != "LOGIFLOW1" )
                continue;
            if ( id.empty () || id.size () > 128 || id == local_id_ )
                continue;
            const auto peer_port = parse_bounded_uint ( port_str, 1, 65535 );
            if ( !peer_port )
                continue;
            char ip_buf[ INET_ADDRSTRLEN ]{};
            inet_ntop ( AF_INET, &from.sin_addr, ip_buf, sizeof ( ip_buf ) );
            DiscoveredPeer peer;
            peer.id            = std::move ( id );
            peer.name          = hex_decode ( name_hex ).value_or ( peer.id );
            peer.host          = ip_buf;
            peer.port          = *peer_port;
            peer.screen_width  = parse_bounded_uint ( w_str, 640, 16384 ).value_or ( 1920 );
            peer.screen_height = parse_bounded_uint ( h_str, 480, 16384 ).value_or ( 1080 );
            peer.last_seen_ms  = monotonic_ms ();
            {
                std::lock_guard lock ( mutex_ );
                auto            it = std::ranges::find ( peers_, peer.id, &DiscoveredPeer::id );
                if ( it != peers_.end () )
                    *it = peer;
                else if ( peers_.size () < kMaxDiscoveredPeers )
                    peers_.push_back ( peer );
                else
                {
                    auto oldest = std::ranges::min_element ( peers_, {}, &DiscoveredPeer::last_seen_ms );
                    *oldest     = peer;
                }
            }
            if ( callbacks_.on_discovered )
                callbacks_.on_discovered ( peer );
        }
    }
}

bool Controller::broadcast_presence ( unsigned udp_port, std::string_view target_address )
{
    const int us = ::socket ( AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, IPPROTO_UDP );
    if ( us < 0 )
        return false;
    int bcast = 1;
    setsockopt ( us, SOL_SOCKET, SO_BROADCAST, &bcast, sizeof ( bcast ) );
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons ( static_cast<std::uint16_t> ( udp_port ) );
    const std::string target_str ( target_address );
    if ( inet_pton ( AF_INET, target_str.c_str (), &addr.sin_addr ) != 1 )
        addr.sin_addr.s_addr = htonl ( INADDR_BROADCAST );
    const unsigned    port     = bound_port_.load () ? bound_port_.load () : 59835u;
    const std::string id_tok   = local_id_.empty () ? std::string ( "local" ) : local_id_;
    const std::string name_tok = local_name_.empty () ? id_tok : local_name_;
    const std::string payload  = "LOGIFLOW1 " + id_tok + " " + crypto::hex_encode_upper ( name_tok ) + " "
                               + std::to_string ( port ) + " " + std::to_string ( screen_w_ ) + " "
                               + std::to_string ( screen_h_ );
    const ssize_t     sent     = ::sendto (
        us,
        payload.data (),
        payload.size (),
        0,
        reinterpret_cast<const sockaddr*> ( &addr ),
        sizeof ( addr )
    );
    ::close ( us );
    return sent == static_cast<ssize_t> ( payload.size () );
}

bool Controller::send_packet (
    std::string_view host,
    unsigned         port,
    std::string_view message_body,
    std::string_view pin_override,
    unsigned         timeout_ms,
    std::string*     reply_out
)
{
    const int fd = connect_host ( host, port, timeout_ms );
    if ( fd < 0 )
        return false;
    const std::string      nonce = build_nonce ();
    const std::string_view key   = pin_override.empty () ? std::string_view ( pin_ ) : pin_override;
    const std::string      mac   = hmac_sha256_hex ( key, nonce + "|" + std::string ( message_body ) );
    const std::string      frame = mac + "|" + nonce + "|" + std::string ( message_body ) + "\n";
    const bool             ok    = send_all ( fd, frame );
    const auto             reply = ok ? recv_line ( fd, 4096 ) : std::nullopt;
    ::close ( fd );
    if ( reply_out && reply )
        *reply_out = *reply;
    return reply && reply->starts_with ( "OK " );
}

bool Controller::send_edge_switch (
    const PeerConfig& peer,
    double            normalized_axis,
    std::string_view  clipboard_utf8,
    std::string_view  pin_override,
    unsigned          timeout_ms
)
{
    if ( clipboard_utf8.size () > kMaxClipboardUtf8Bytes )
        return false;
    const std::string clip_hex = clipboard_utf8.empty () ? "-" : crypto::hex_encode_upper ( clipboard_utf8 );
    char              norm_buf[ 32 ]{};
    std::snprintf ( norm_buf, sizeof ( norm_buf ), "%.4f", std::clamp ( normalized_axis, 0.0, 1.0 ) );
    const std::string id_tok   = local_id_.empty () ? std::string ( "local" ) : local_id_;
    const std::string name_tok = local_name_.empty () ? id_tok : local_name_;
    const std::string body     = "EDGE " + id_tok + " " + crypto::hex_encode_upper ( name_tok ) + " "
                               + std::string ( edge_name ( peer.edge ) ) + " " + std::to_string ( peer.host_slot ) + " "
                               + norm_buf + " " + clip_hex;
    return send_packet ( peer.host, peer.port, body, pin_override, timeout_ms );
}

bool Controller::send_clipboard (
    const PeerConfig& peer,
    std::string_view  clipboard_utf8,
    std::string_view  pin_override,
    unsigned          timeout_ms
)
{
    if ( clipboard_utf8.size () > kMaxClipboardUtf8Bytes )
        return false;
    const std::string clip_hex = clipboard_utf8.empty () ? "-" : crypto::hex_encode_upper ( clipboard_utf8 );
    return send_packet ( peer.host, peer.port, "CLIP " + clip_hex, pin_override, timeout_ms );
}

bool Controller::ping_peer ( std::string_view host, unsigned port, std::string_view pin_override, unsigned timeout_ms )
{
    return send_packet ( host, port, "PING", pin_override, timeout_ms );
}

} // namespace loo_flow
#else // _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../windows-native/flow.hpp"

#include <algorithm>
#include <vector>

namespace loo_flow
{
namespace
{

ui_settings::FlowEdge to_win_edge ( Edge edge )
{
    switch ( edge )
    {
    case Edge::left:
        return ui_settings::FlowEdge::left;
    case Edge::right:
        return ui_settings::FlowEdge::right;
    case Edge::top:
        return ui_settings::FlowEdge::top;
    case Edge::bottom:
        return ui_settings::FlowEdge::bottom;
    }
    return ui_settings::FlowEdge::right;
}

Edge from_win_edge ( ui_settings::FlowEdge edge )
{
    switch ( edge )
    {
    case ui_settings::FlowEdge::left:
        return Edge::left;
    case ui_settings::FlowEdge::right:
        return Edge::right;
    case ui_settings::FlowEdge::top:
        return Edge::top;
    case ui_settings::FlowEdge::bottom:
        return Edge::bottom;
    }
    return Edge::right;
}

ui_settings::FlowPeerConfig to_win_peer ( const PeerConfig& p )
{
    ui_settings::FlowPeerConfig out;
    out.id            = ui_settings::utf8_to_wide ( p.id );
    out.name          = ui_settings::utf8_to_wide ( p.name );
    out.host          = ui_settings::utf8_to_wide ( p.host );
    out.port          = p.port;
    out.edge          = to_win_edge ( p.edge );
    out.host_slot     = p.host_slot;
    out.screen_width  = p.screen_width;
    out.screen_height = p.screen_height;
    return out;
}

DiscoveredPeer from_win_discovered ( const flow::DiscoveredPeer& p )
{
    DiscoveredPeer out;
    out.id            = ui_settings::wide_to_utf8 ( p.id );
    out.name          = ui_settings::wide_to_utf8 ( p.name );
    out.host          = ui_settings::wide_to_utf8 ( p.host );
    out.port          = p.port;
    out.screen_width  = p.screen_width;
    out.screen_height = p.screen_height;
    out.last_seen_ms  = p.last_seen_ms;
    return out;
}

flow::Controller* as_win ( void* ptr )
{
    return static_cast<flow::Controller*> ( ptr );
}

} // namespace

std::optional<EdgeMatch> evaluate_edge_hit (
    Point                          cursor,
    const Rect&                    bounds,
    const std::vector<PeerConfig>& peers,
    bool                           hold_ctrl,
    bool                           ctrl_down,
    bool                           corner_deadzone
)
{
    std::vector<ui_settings::FlowPeerConfig> win_peers;
    win_peers.reserve ( peers.size () );
    for ( const auto& p : peers )
        win_peers.push_back ( to_win_peer ( p ) );
    const RECT r{ bounds.left, bounds.top, bounds.right, bounds.bottom };
    const auto hit =
        flow::evaluate_edge_hit ( POINT{ cursor.x, cursor.y }, r, win_peers, hold_ctrl, ctrl_down, corner_deadzone );
    if ( !hit )
        return std::nullopt;
    return EdgeMatch{ hit->peer_index, from_win_edge ( hit->edge ), hit->normalized_axis, hit->target_slot };
}

Point map_arrival_cursor ( const Rect& bounds, Edge incoming_edge, double normalized_axis, int inset_px )
{
    const RECT r{ bounds.left, bounds.top, bounds.right, bounds.bottom };
    const auto pt = flow::map_arrival_cursor ( r, to_win_edge ( incoming_edge ), normalized_axis, inset_px );
    return Point{ pt.x, pt.y };
}

std::string hmac_sha256_hex ( std::string_view key, std::string_view payload )
{
    return crypto::hmac_sha256_hex ( key, payload );
}

std::string local_computer_name_utf8 ()
{
    return flow::local_computer_name_utf8 ();
}

Controller::~Controller ()
{
    stop ();
    delete as_win ( win_impl_ );
    win_impl_ = nullptr;
}

bool Controller::start (
    unsigned    tcp_port,
    std::string pin_utf8,
    std::string local_id,
    std::string local_name,
    unsigned    screen_w,
    unsigned    screen_h,
    Callbacks   callbacks,
    bool        enable_udp_discovery,
    unsigned    udp_port,
    std::string bind_address
)
{
    stop ();
    if ( pin_utf8.empty () )
        return false;
    if ( !win_impl_ )
        win_impl_ = new flow::Controller ();
    auto* impl = as_win ( win_impl_ );

    pin_        = pin_utf8;
    local_id_   = local_id;
    local_name_ = local_name;
    screen_w_   = screen_w;
    screen_h_   = screen_h;
    callbacks_  = std::move ( callbacks );

    flow::Controller::Callbacks wcb;
    if ( callbacks_.on_edge_enter )
    {
        wcb.on_edge_enter = [ this ] ( const flow::EdgeEvent& wev )
        {
            EdgeEvent ev;
            ev.peer_id         = ui_settings::wide_to_utf8 ( wev.peer_id );
            ev.peer_name       = ui_settings::wide_to_utf8 ( wev.peer_name );
            ev.incoming_edge   = from_win_edge ( wev.edge );
            ev.normalized_axis = wev.normalized_axis;
            ev.target_slot     = wev.target_slot;
            ev.clipboard_utf8  = ui_settings::wide_to_utf8 ( wev.clipboard_text );
            if ( callbacks_.on_edge_enter )
                callbacks_.on_edge_enter ( ev );
        };
    }
    if ( callbacks_.on_clipboard )
    {
        wcb.on_clipboard = [ this ] ( const std::wstring& text )
        {
            if ( callbacks_.on_clipboard )
                callbacks_.on_clipboard ( ui_settings::wide_to_utf8 ( text ) );
        };
    }
    if ( callbacks_.on_discovered )
    {
        wcb.on_discovered = [ this ] ( const flow::DiscoveredPeer& p )
        {
            if ( callbacks_.on_discovered )
                callbacks_.on_discovered ( from_win_discovered ( p ) );
        };
    }

    const bool ok = impl->start (
        tcp_port,
        std::move ( pin_utf8 ),
        std::move ( local_id ),
        std::move ( local_name ),
        screen_w,
        screen_h,
        std::move ( wcb ),
        enable_udp_discovery,
        udp_port,
        bind_address
    );
    if ( !ok )
    {
        running_.store ( false );
        bound_port_.store ( 0 );
        bound_udp_port_.store ( 0 );
        return false;
    }
    bound_port_.store ( impl->bound_port () );
    bound_udp_port_.store ( impl->bound_udp_port () );
    running_.store ( true );
    return true;
}

void Controller::stop ()
{
    running_.store ( false );
    if ( win_impl_ )
        as_win ( win_impl_ )->stop ();
    bound_port_.store ( 0 );
    bound_udp_port_.store ( 0 );
}

std::vector<DiscoveredPeer> Controller::discovered_peers () const
{
    if ( !win_impl_ )
        return {};
    const auto                  win_peers = as_win ( win_impl_ )->discovered_peers ();
    std::vector<DiscoveredPeer> out;
    out.reserve ( win_peers.size () );
    for ( const auto& p : win_peers )
        out.push_back ( from_win_discovered ( p ) );
    return out;
}

bool Controller::send_edge_switch (
    const PeerConfig& peer,
    double            normalized_axis,
    std::string_view  clipboard_utf8,
    std::string_view  pin_override,
    unsigned          timeout_ms
)
{
    const std::string_view key   = pin_override.empty () ? std::string_view ( pin_ ) : pin_override;
    const auto             wpeer = to_win_peer ( peer );
    const auto             wclip = ui_settings::utf8_to_wide ( clipboard_utf8 );
    if ( win_impl_ )
        return as_win ( win_impl_ )->send_edge_switch ( wpeer, normalized_axis, wclip, key, timeout_ms );
    flow::Controller tmp;
    return tmp.send_edge_switch ( wpeer, normalized_axis, wclip, key, timeout_ms );
}

bool Controller::send_clipboard (
    const PeerConfig& peer,
    std::string_view  clipboard_utf8,
    std::string_view  pin_override,
    unsigned          timeout_ms
)
{
    const std::string_view key   = pin_override.empty () ? std::string_view ( pin_ ) : pin_override;
    const auto             wpeer = to_win_peer ( peer );
    const auto             wclip = ui_settings::utf8_to_wide ( clipboard_utf8 );
    if ( win_impl_ )
        return as_win ( win_impl_ )->send_clipboard ( wpeer, wclip, key, timeout_ms );
    flow::Controller tmp;
    return tmp.send_clipboard ( wpeer, wclip, key, timeout_ms );
}

bool Controller::ping_peer ( std::string_view host, unsigned port, std::string_view pin_override, unsigned timeout_ms )
{
    const std::string_view key   = pin_override.empty () ? std::string_view ( pin_ ) : pin_override;
    const auto             whost = ui_settings::utf8_to_wide ( host );
    if ( win_impl_ )
        return as_win ( win_impl_ )->ping_peer ( whost, port, key, timeout_ms );
    flow::Controller tmp;
    return tmp.ping_peer ( whost, port, key, timeout_ms );
}

bool Controller::broadcast_presence ( unsigned udp_port, std::string_view target_address )
{
    if ( win_impl_ )
        return as_win ( win_impl_ )->broadcast_presence ( udp_port, target_address );
    flow::Controller tmp;
    return tmp.broadcast_presence ( udp_port, target_address );
}

} // namespace loo_flow
#endif // _WIN32
