#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace loo_flow::crypto
{

inline std::array<std::uint8_t, 32> sha256_bytes ( std::string_view input )
{
    static constexpr std::uint32_t K[ 64 ] = {
        0x428a2f98u,
        0x71374491u,
        0xb5c0fbcfu,
        0xe9b5dba5u,
        0x3956c25bu,
        0x59f111f1u,
        0x923f82a4u,
        0xab1c5ed5u,
        0xd807aa98u,
        0x12835b01u,
        0x243185beu,
        0x550c7dc3u,
        0x72be5d74u,
        0x80deb1feu,
        0x9bdc06a7u,
        0xc19bf174u,
        0xe49b69c1u,
        0xefbe4786u,
        0x0fc19dc6u,
        0x240ca1ccu,
        0x2de92c6fu,
        0x4a7484aau,
        0x5cb0a9dcu,
        0x76f988dau,
        0x983e5152u,
        0xa831c66du,
        0xb00327c8u,
        0xbf597fc7u,
        0xc6e00bf3u,
        0xd5a79147u,
        0x06ca6351u,
        0x14292967u,
        0x27b70a85u,
        0x2e1b2138u,
        0x4d2c6dfcu,
        0x53380d13u,
        0x650a7354u,
        0x766a0abbu,
        0x81c2c92eu,
        0x92722c85u,
        0xa2bfe8a1u,
        0xa81a664bu,
        0xc24b8b70u,
        0xc76c51a3u,
        0xd192e819u,
        0xd6990624u,
        0xf40e3585u,
        0x106aa070u,
        0x19a4c116u,
        0x1e376c08u,
        0x2748774cu,
        0x34b0bcb5u,
        0x391c0cb3u,
        0x4ed8aa4au,
        0x5b9cca4fu,
        0x682e6ff3u,
        0x748f82eeu,
        0x78a5636fu,
        0x84c87814u,
        0x8cc70208u,
        0x90befffau,
        0xa4506cebu,
        0xbef9a3f7u,
        0xc67178f2u
    };

    std::uint32_t state[ 8 ] =
        { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };

    auto rotr = [] ( std::uint32_t x, unsigned n ) -> std::uint32_t
    {
        return ( x >> n ) | ( x << ( 32 - n ) );
    };

    const std::uint64_t       bit_len   = static_cast<std::uint64_t> ( input.size () ) * 8u;
    const std::size_t         rem       = ( input.size () + 1 ) % 64;
    const std::size_t         pad_zeros = ( rem <= 56 ) ? ( 56 - rem ) : ( 120 - rem );
    std::vector<std::uint8_t> msg;
    msg.reserve ( input.size () + 1 + pad_zeros + 8 );
    msg.insert (
        msg.end (),
        reinterpret_cast<const std::uint8_t*> ( input.data () ),
        reinterpret_cast<const std::uint8_t*> ( input.data () ) + input.size ()
    );
    msg.push_back ( 0x80u );
    msg.insert ( msg.end (), pad_zeros, 0x00u );
    for ( int i = 7; i >= 0; --i )
        msg.push_back ( static_cast<std::uint8_t> ( ( bit_len >> ( i * 8 ) ) & 0xFFu ) );

    for ( std::size_t off = 0; off < msg.size (); off += 64 )
    {
        std::uint32_t w[ 64 ]{};
        for ( int i = 0; i < 16; ++i )
        {
            const std::size_t idx = off + static_cast<std::size_t> ( i ) * 4;
            w[ i ]                = ( std::uint32_t ( msg[ idx ] ) << 24 ) | ( std::uint32_t ( msg[ idx + 1 ] ) << 16 )
                                  | ( std::uint32_t ( msg[ idx + 2 ] ) << 8 ) | std::uint32_t ( msg[ idx + 3 ] );
        }
        for ( int i = 16; i < 64; ++i )
        {
            const std::uint32_t s0 = rotr ( w[ i - 15 ], 7 ) ^ rotr ( w[ i - 15 ], 18 ) ^ ( w[ i - 15 ] >> 3 );
            const std::uint32_t s1 = rotr ( w[ i - 2 ], 17 ) ^ rotr ( w[ i - 2 ], 19 ) ^ ( w[ i - 2 ] >> 10 );
            w[ i ]                 = w[ i - 16 ] + s0 + w[ i - 7 ] + s1;
        }
        std::uint32_t a = state[ 0 ], b = state[ 1 ], c = state[ 2 ], d = state[ 3 ];
        std::uint32_t e = state[ 4 ], f = state[ 5 ], g = state[ 6 ], h = state[ 7 ];
        for ( int i = 0; i < 64; ++i )
        {
            const std::uint32_t S1    = rotr ( e, 6 ) ^ rotr ( e, 11 ) ^ rotr ( e, 25 );
            const std::uint32_t ch    = ( e & f ) ^ ( ( ~e ) & g );
            const std::uint32_t temp1 = h + S1 + ch + K[ i ] + w[ i ];
            const std::uint32_t S0    = rotr ( a, 2 ) ^ rotr ( a, 13 ) ^ rotr ( a, 22 );
            const std::uint32_t maj   = ( a & b ) ^ ( a & c ) ^ ( b & c );
            const std::uint32_t temp2 = S0 + maj;
            h                         = g;
            g                         = f;
            f                         = e;
            e                         = d + temp1;
            d                         = c;
            c                         = b;
            b                         = a;
            a                         = temp1 + temp2;
        }
        state[ 0 ] += a;
        state[ 1 ] += b;
        state[ 2 ] += c;
        state[ 3 ] += d;
        state[ 4 ] += e;
        state[ 5 ] += f;
        state[ 6 ] += g;
        state[ 7 ] += h;
    }

    std::array<std::uint8_t, 32> digest{};
    for ( int i = 0; i < 8; ++i )
    {
        digest[ static_cast<std::size_t> ( i ) * 4 + 0 ] = static_cast<std::uint8_t> ( ( state[ i ] >> 24 ) & 0xFFu );
        digest[ static_cast<std::size_t> ( i ) * 4 + 1 ] = static_cast<std::uint8_t> ( ( state[ i ] >> 16 ) & 0xFFu );
        digest[ static_cast<std::size_t> ( i ) * 4 + 2 ] = static_cast<std::uint8_t> ( ( state[ i ] >> 8 ) & 0xFFu );
        digest[ static_cast<std::size_t> ( i ) * 4 + 3 ] = static_cast<std::uint8_t> ( state[ i ] & 0xFFu );
    }
    return digest;
}

inline std::string hex_encode_upper ( std::string_view bytes )
{
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string           out;
    out.reserve ( bytes.size () * 2 );
    for ( unsigned char b : bytes )
    {
        out.push_back ( digits[ b >> 4 ] );
        out.push_back ( digits[ b & 0x0Fu ] );
    }
    return out;
}

inline std::string sha256_hex ( std::string_view input )
{
    const auto digest = sha256_bytes ( input );
    return hex_encode_upper ( { reinterpret_cast<const char*> ( digest.data () ), digest.size () } );
}

inline std::array<std::uint8_t, 32> hmac_sha256_bytes ( std::string_view key, std::string_view payload )
{
    std::array<std::uint8_t, 64> key_block{};
    if ( key.size () > 64 )
    {
        const auto hashed = sha256_bytes ( key );
        std::memcpy ( key_block.data (), hashed.data (), hashed.size () );
    }
    else if ( !key.empty () )
    {
        std::memcpy ( key_block.data (), key.data (), key.size () );
    }

    std::string inner;
    inner.reserve ( 64 + payload.size () );
    for ( std::size_t i = 0; i < 64; ++i )
        inner.push_back ( static_cast<char> ( key_block[ i ] ^ 0x36u ) );
    inner.append ( payload );
    const auto inner_hash = sha256_bytes ( inner );

    std::string outer;
    outer.reserve ( 64 + 32 );
    for ( std::size_t i = 0; i < 64; ++i )
        outer.push_back ( static_cast<char> ( key_block[ i ] ^ 0x5Cu ) );
    outer.append ( reinterpret_cast<const char*> ( inner_hash.data () ), inner_hash.size () );
    return sha256_bytes ( outer );
}

inline std::string hmac_sha256_hex ( std::string_view key, std::string_view payload )
{
    const auto mac = hmac_sha256_bytes ( key, payload );
    return hex_encode_upper ( { reinterpret_cast<const char*> ( mac.data () ), mac.size () } );
}

inline bool constant_time_equal ( std::string_view a, std::string_view b )
{
    if ( a.size () != b.size () )
        return false;
    unsigned char diff = 0;
    for ( std::size_t i = 0; i < a.size (); ++i )
        diff |= static_cast<unsigned char> ( a[ i ] ) ^ static_cast<unsigned char> ( b[ i ] );
    return diff == 0;
}

} // namespace loo_flow::crypto
