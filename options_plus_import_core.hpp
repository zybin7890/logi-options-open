#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace options_plus_import
{

struct CoreSnapshot
{
    bool                    found{};
    std::size_t             db_bytes{};
    unsigned                profile_count{};
    unsigned                macro_count{};
    std::optional<bool>     use_system_theme;
    std::optional<bool>     battery_notify;
    std::optional<bool>     high_res_dpi;
    std::optional<double>   pointer_value;
    std::optional<bool>     scroll_inverted;
    std::optional<bool>     scroll_smooth;
    std::optional<bool>     smartshift_enabled;
    std::optional<bool>     smartshift_ratchet;
    std::optional<unsigned> smartshift_sensitivity;
    std::optional<bool>     thumb_inverted;
    std::optional<bool>     thumb_smooth;
    std::string             error_utf8;
};

struct MacroCardSummary
{
    std::string attribute;
    std::string type;
    std::string application_id;
    std::string detail;
};

struct MacroJsonDocument
{
    std::string                   id;
    std::string                   name;
    std::string                   description;
    std::vector<std::string>      categories;
    std::vector<MacroCardSummary> cards;
    std::string                   error_utf8;
    bool                          valid () const
    {
        return error_utf8.empty () && !cards.empty ();
    }
};

namespace detail
{

inline void append_utf8 ( std::string& out, std::uint32_t cp )
{
    if ( cp <= 0x7Fu )
    {
        out.push_back ( static_cast<char> ( cp ) );
    }
    else if ( cp <= 0x7FFu )
    {
        out.push_back ( static_cast<char> ( 0xC0u | ( cp >> 6 ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( cp & 0x3Fu ) ) );
    }
    else if ( cp <= 0xFFFFu )
    {
        out.push_back ( static_cast<char> ( 0xE0u | ( cp >> 12 ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( cp & 0x3Fu ) ) );
    }
    else if ( cp <= 0x10FFFFu )
    {
        out.push_back ( static_cast<char> ( 0xF0u | ( cp >> 18 ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( ( cp >> 12 ) & 0x3Fu ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( ( cp >> 6 ) & 0x3Fu ) ) );
        out.push_back ( static_cast<char> ( 0x80u | ( cp & 0x3Fu ) ) );
    }
}

inline int hex_digit ( char ch )
{
    if ( ch >= '0' && ch <= '9' )
        return ch - '0';
    if ( ch >= 'A' && ch <= 'F' )
        return ch - 'A' + 10;
    if ( ch >= 'a' && ch <= 'f' )
        return ch - 'a' + 10;
    return -1;
}

inline std::optional<std::uint32_t> parse_hex4 ( std::string_view text, std::size_t pos )
{
    if ( pos + 4 > text.size () )
        return std::nullopt;
    std::uint32_t val = 0;
    for ( int i = 0; i < 4; ++i )
    {
        const int d = hex_digit ( text[ pos + static_cast<std::size_t> ( i ) ] );
        if ( d < 0 )
            return std::nullopt;
        val = ( val << 4 ) | static_cast<std::uint32_t> ( d );
    }
    return val;
}

inline std::optional<std::pair<std::string, std::size_t>> parse_json_string_at (
    std::string_view text,
    std::size_t      pos
)
{
    if ( pos >= text.size () || text[ pos ] != '"' )
        return std::nullopt;
    std::string out;
    for ( std::size_t i = pos + 1; i < text.size (); ++i )
    {
        const char ch = text[ i ];
        if ( ch == '\\' )
        {
            if ( ++i >= text.size () )
                return std::nullopt;
            switch ( text[ i ] )
            {
            case '"':
                out.push_back ( '"' );
                break;
            case '\\':
                out.push_back ( '\\' );
                break;
            case '/':
                out.push_back ( '/' );
                break;
            case 'b':
                out.push_back ( '\b' );
                break;
            case 'f':
                out.push_back ( '\f' );
                break;
            case 'n':
                out.push_back ( '\n' );
                break;
            case 'r':
                out.push_back ( '\r' );
                break;
            case 't':
                out.push_back ( '\t' );
                break;
            case 'u':
            {
                const auto hi = parse_hex4 ( text, i + 1 );
                if ( !hi )
                    return std::nullopt;
                i += 4;
                std::uint32_t cp = *hi;
                if ( cp >= 0xD800u && cp <= 0xDBFFu && i + 6 < text.size () && text[ i + 1 ] == '\\'
                     && text[ i + 2 ] == 'u' )
                {
                    if ( const auto lo = parse_hex4 ( text, i + 3 ); lo && *lo >= 0xDC00u && *lo <= 0xDFFFu )
                    {
                        i += 6;
                        cp = 0x10000u + ( ( cp - 0xD800u ) << 10 ) + ( *lo - 0xDC00u );
                    }
                }
                append_utf8 ( out, cp );
                break;
            }
            default:
                out.push_back ( text[ i ] );
                break;
            }
        }
        else if ( ch == '"' )
        {
            return std::make_pair ( std::move ( out ), i + 1 );
        }
        else
        {
            out.push_back ( ch );
        }
    }
    return std::nullopt;
}

inline std::string json_escape ( std::string_view value )
{
    static constexpr char hex[] = "0123456789abcdef";
    std::string           out;
    out.reserve ( value.size () + 2 );
    out.push_back ( '"' );
    for ( unsigned char c : value )
    {
        switch ( c )
        {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if ( c < 0x20u )
            {
                out += "\\u00";
                out.push_back ( hex[ c >> 4 ] );
                out.push_back ( hex[ c & 0x0Fu ] );
            }
            else
            {
                out.push_back ( static_cast<char> ( c ) );
            }
            break;
        }
    }
    out.push_back ( '"' );
    return out;
}

inline std::optional<std::size_t> find_key_value_start (
    std::string_view text,
    std::string_view key,
    std::size_t      from = 0
)
{
    const std::string needle = "\"" + std::string ( key ) + "\"";
    bool              in_str = false;
    bool              esc    = false;
    for ( std::size_t i = from; i < text.size (); ++i )
    {
        const char ch = text[ i ];
        if ( in_str )
        {
            if ( esc )
                esc = false;
            else if ( ch == '\\' )
                esc = true;
            else if ( ch == '"' )
                in_str = false;
            continue;
        }
        if ( ch == '"' )
        {
            if ( text.substr ( i ).starts_with ( needle ) )
            {
                std::size_t pos = i + needle.size ();
                while (
                    pos < text.size ()
                    && ( text[ pos ] == ' ' || text[ pos ] == '\t' || text[ pos ] == '\r' || text[ pos ] == '\n' )
                )
                    ++pos;
                if ( pos < text.size () && text[ pos ] == ':' )
                {
                    ++pos;
                    while (
                        pos < text.size ()
                        && ( text[ pos ] == ' ' || text[ pos ] == '\t' || text[ pos ] == '\r' || text[ pos ] == '\n' )
                    )
                        ++pos;
                    return pos;
                }
            }
            in_str = true;
        }
    }
    return std::nullopt;
}

inline std::string_view extract_delimited_block (
    std::string_view text,
    std::size_t      start_pos,
    char             open_ch,
    char             close_ch
)
{
    if ( start_pos >= text.size () || text[ start_pos ] != open_ch )
        return {};
    int  depth  = 0;
    bool in_str = false;
    bool esc    = false;
    for ( std::size_t i = start_pos; i < text.size (); ++i )
    {
        const char ch = text[ i ];
        if ( in_str )
        {
            if ( esc )
                esc = false;
            else if ( ch == '\\' )
                esc = true;
            else if ( ch == '"' )
                in_str = false;
            continue;
        }
        if ( ch == '"' )
        {
            in_str = true;
            continue;
        }
        if ( ch == open_ch )
            ++depth;
        else if ( ch == close_ch )
        {
            if ( --depth == 0 )
                return text.substr ( start_pos, i - start_pos + 1 );
        }
    }
    return {};
}

inline std::string_view extract_brace_block ( std::string_view text, std::string_view key )
{
    const auto start_opt = find_key_value_start ( text, key );
    if ( !start_opt )
        return {};
    return extract_delimited_block ( text, *start_opt, '{', '}' );
}

inline std::string_view extract_array_block ( std::string_view text, std::string_view key )
{
    const auto start_opt = find_key_value_start ( text, key );
    if ( !start_opt )
        return {};
    return extract_delimited_block ( text, *start_opt, '[', ']' );
}

inline std::vector<std::string_view> array_elements ( std::string_view array_json )
{
    std::vector<std::string_view> out;
    if ( array_json.size () < 2 || array_json.front () != '[' || array_json.back () != ']' )
        return out;
    std::size_t       i   = 1;
    const std::size_t end = array_json.size () - 1;
    while ( i < end )
    {
        while (
            i < end
            && ( array_json[ i ] == ' ' || array_json[ i ] == '\t' || array_json[ i ] == '\r' || array_json[ i ] == '\n'
                 || array_json[ i ] == ',' )
        )
            ++i;
        if ( i >= end )
            break;
        if ( array_json[ i ] == '{' )
        {
            const auto blk = extract_delimited_block ( array_json, i, '{', '}' );
            if ( blk.empty () )
                break;
            out.push_back ( blk );
            i += blk.size ();
        }
        else if ( array_json[ i ] == '[' )
        {
            const auto blk = extract_delimited_block ( array_json, i, '[', ']' );
            if ( blk.empty () )
                break;
            out.push_back ( blk );
            i += blk.size ();
        }
        else if ( array_json[ i ] == '"' )
        {
            const auto parsed = parse_json_string_at ( array_json, i );
            if ( !parsed )
                break;
            out.push_back ( array_json.substr ( i, parsed->second - i ) );
            i = parsed->second;
        }
        else
        {
            const std::size_t start = i;
            while (
                i < end && array_json[ i ] != ',' && array_json[ i ] != ' ' && array_json[ i ] != '\t'
                && array_json[ i ] != '\r' && array_json[ i ] != '\n'
            )
                ++i;
            out.push_back ( array_json.substr ( start, i - start ) );
        }
    }
    return out;
}

inline std::optional<bool> read_bool ( std::string_view text, std::string_view key )
{
    const auto pos = find_key_value_start ( text, key );
    if ( !pos )
        return std::nullopt;
    const auto rest = text.substr ( *pos );
    if ( rest.starts_with ( "true" ) )
        return true;
    if ( rest.starts_with ( "false" ) )
        return false;
    return std::nullopt;
}

inline std::optional<double> read_number ( std::string_view text, std::string_view key )
{
    const auto pos = find_key_value_start ( text, key );
    if ( !pos )
        return std::nullopt;
    std::size_t end = *pos;
    while (
        end < text.size ()
        && ( std::isdigit ( static_cast<unsigned char> ( text[ end ] ) ) || text[ end ] == '.' || text[ end ] == '-'
             || text[ end ] == '+' || text[ end ] == 'e' || text[ end ] == 'E' )
    )
        ++end;
    if ( end == *pos )
        return std::nullopt;
    const std::string num ( text.substr ( *pos, end - *pos ) );
    char*             ptr = nullptr;
    const double      val = std::strtod ( num.c_str (), &ptr );
    if ( !ptr || ptr == num.c_str () )
        return std::nullopt;
    return val;
}

inline std::optional<std::string> read_string ( std::string_view text, std::string_view key )
{
    const auto pos = find_key_value_start ( text, key );
    if ( !pos || *pos >= text.size () || text[ *pos ] != '"' )
        return std::nullopt;
    const auto parsed = parse_json_string_at ( text, *pos );
    if ( !parsed )
        return std::nullopt;
    return std::move ( parsed->first );
}

} // namespace detail

inline CoreSnapshot parse_settings_json_core ( std::string_view json )
{
    CoreSnapshot snap;
    if ( json.empty () )
        return snap;
    snap.found    = true;
    snap.db_bytes = json.size ();

    std::size_t pos = 0;
    while ( ( pos = json.find ( "\"profile-", pos ) ) != std::string_view::npos )
    {
        ++snap.profile_count;
        pos += 9;
    }

    if ( const auto macros = detail::extract_array_block ( json, "macro_infos" ); !macros.empty () )
    {
        snap.macro_count = static_cast<unsigned> ( detail::array_elements ( macros ).size () );
    }
    else if ( const auto macros = detail::extract_array_block ( json, "macros" ); !macros.empty () )
    {
        snap.macro_count = static_cast<unsigned> ( detail::array_elements ( macros ).size () );
    }

    snap.use_system_theme = detail::read_bool ( json, "use_system_theme" );
    if ( const auto bat = detail::extract_brace_block ( json, "battery_notify" ); !bat.empty () )
    {
        snap.battery_notify = true;
    }

    if ( const auto ptr = detail::extract_brace_block ( json, "pointerSpeed" ); !ptr.empty () )
    {
        snap.high_res_dpi  = detail::read_bool ( ptr, "highResolutionSensorActive" );
        snap.pointer_value = detail::read_number ( ptr, "value" );
    }

    if ( const auto scroll = detail::extract_brace_block ( json, "mouseScrollWheelSettings" ); !scroll.empty () )
    {
        if ( const auto dir = detail::read_string ( scroll, "dir" ) )
            snap.scroll_inverted = ( *dir != "STANDARD" );
        snap.scroll_smooth = detail::read_bool ( scroll, "isSmooth" );
        if ( const auto ss = detail::extract_brace_block ( scroll, "smartshift" ); !ss.empty () )
        {
            snap.smartshift_enabled = detail::read_bool ( ss, "isEnabled" );
            if ( const auto mode = detail::read_string ( ss, "mode" ) )
                snap.smartshift_ratchet = ( *mode == "RATCHET" );
            if ( const auto sens = detail::read_number ( ss, "sensitivity" ) )
                snap.smartshift_sensitivity = static_cast<unsigned> ( std::clamp ( std::lround ( *sens ), 0l, 100l ) );
        }
    }

    if ( const auto thumb = detail::extract_brace_block ( json, "mouseThumbWheelSettings" ); !thumb.empty () )
    {
        if ( const auto dir = detail::read_string ( thumb, "dir" ) )
            snap.thumb_inverted = ( *dir != "STANDARD" );
        snap.thumb_smooth = detail::read_bool ( thumb, "isSmooth" );
    }

    return snap;
}

// Parses either an official Options+ macro document ({"name":...,"cards":[...]})
// or the first entry inside {"macro_infos":[...]}.
inline MacroJsonDocument parse_macro_json_summary ( std::string_view json )
{
    MacroJsonDocument doc;
    if ( json.empty () )
    {
        doc.error_utf8 = "Empty macro JSON payload";
        return doc;
    }
    std::string_view target = json;
    if ( const auto list = detail::extract_array_block ( json, "macro_infos" ); !list.empty () )
    {
        const auto elems = detail::array_elements ( list );
        if ( elems.empty () )
        {
            doc.error_utf8 = "Empty macro_infos array";
            return doc;
        }
        target = elems.front ();
    }
    if ( const auto id = detail::read_string ( target, "id" ) )
        doc.id = *id;
    if ( const auto name = detail::read_string ( target, "name" ) )
        doc.name = *name;
    if ( const auto desc = detail::read_string ( target, "description" ) )
        doc.description = *desc;
    if ( const auto cats = detail::extract_array_block ( target, "categories" ); !cats.empty () )
    {
        for ( const auto el : detail::array_elements ( cats ) )
        {
            if ( const auto parsed = detail::parse_json_string_at ( el, 0 ) )
                doc.categories.push_back ( parsed->first );
        }
    }
    const auto cards_arr = detail::extract_array_block ( target, "cards" );
    if ( cards_arr.empty () )
    {
        doc.error_utf8 = "Missing cards array in macro JSON";
        return doc;
    }
    for ( const auto card : detail::array_elements ( cards_arr ) )
    {
        MacroCardSummary summary;
        summary.attribute      = detail::read_string ( card, "attribute" ).value_or ( "" );
        summary.application_id = detail::read_string ( card, "applicationId" ).value_or ( "" );
        const auto macro       = detail::extract_brace_block ( card, "macro" );
        if ( !macro.empty () )
        {
            summary.type = detail::read_string ( macro, "type" ).value_or ( "" );
            if ( summary.type == "TEXT_BLOCK" )
            {
                summary.detail =
                    detail::read_string ( detail::extract_brace_block ( macro, "textBlock" ), "text" ).value_or ( "" );
            }
            else if ( summary.type == "DELAY" )
            {
                if ( const auto ms =
                         detail::read_number ( detail::extract_brace_block ( macro, "delay" ), "durationMs" ) )
                    summary.detail = std::to_string ( static_cast<long> ( std::lround ( *ms ) ) );
            }
            else if ( summary.type == "KEYSTROKE" )
            {
                summary.detail = detail::read_string ( macro, "actionName" ).value_or ( "" );
            }
            else if ( summary.type == "OPEN_WEB_PAGE" )
            {
                summary.detail = detail::read_string ( detail::extract_brace_block ( macro, "open_web_page" ), "url" )
                                     .value_or ( "" );
            }
            else if ( summary.type == "OPEN_FILE_FOLDER" )
            {
                const auto obj = detail::extract_brace_block ( macro, "open_file_folder" );
                summary.detail = detail::read_string ( obj, "path" )
                                     .value_or ( detail::read_string ( obj, "appName" ).value_or ( "" ) );
            }
            else if ( summary.type == "APP_WINDOWS_MANAGEMENT" )
            {
                summary.detail =
                    detail::read_string ( detail::extract_brace_block ( macro, "appWindowsManagement" ), "action" )
                        .value_or ( "" );
            }
        }
        doc.cards.push_back ( std::move ( summary ) );
    }
    if ( doc.cards.empty () )
        doc.error_utf8 = "No cards found in macro JSON";
    return doc;
}

// Exports an official-compatible macro_infos wrapper JSON document.
inline std::string export_macro_json_document ( const MacroJsonDocument& doc )
{
    std::string out = "{\"id\":";
    out += detail::json_escape ( doc.id.empty () ? "custom_macro" : doc.id );
    out += ",\"name\":";
    out += detail::json_escape ( doc.name );
    out += ",\"description\":";
    out += detail::json_escape ( doc.description );
    out += ",\"state\":\"ACTIVE\",\"originType\":\"USER_DEFINED\",\"categories\":[";
    for ( std::size_t i = 0; i < doc.categories.size (); ++i )
    {
        if ( i )
            out.push_back ( ',' );
        out += detail::json_escape ( doc.categories[ i ] );
    }
    out += "],\"cards\":[";
    for ( std::size_t i = 0; i < doc.cards.size (); ++i )
    {
        if ( i )
            out.push_back ( ',' );
        const auto& c = doc.cards[ i ];
        out += "{\"attribute\":";
        out += detail::json_escape ( c.attribute.empty () ? "MACRO_PLAYBACK" : c.attribute );
        if ( !c.application_id.empty () )
        {
            out += ",\"applicationId\":";
            out += detail::json_escape ( c.application_id );
        }
        out += ",\"macro\":{\"type\":";
        out += detail::json_escape ( c.type );
        if ( c.type == "TEXT_BLOCK" )
        {
            out += ",\"textBlock\":{\"text\":" + detail::json_escape ( c.detail ) + "}";
        }
        else if ( c.type == "DELAY" )
        {
            const long ms = std::max ( 0l, std::strtol ( c.detail.c_str (), nullptr, 10 ) );
            out += ",\"delay\":{\"durationMs\":" + std::to_string ( ms ) + "}";
        }
        else if ( c.type == "OPEN_WEB_PAGE" )
        {
            out += ",\"open_web_page\":{\"url\":" + detail::json_escape ( c.detail ) + "}";
        }
        else if ( c.type == "OPEN_FILE_FOLDER" )
        {
            out += ",\"open_file_folder\":{\"path\":" + detail::json_escape ( c.detail ) + "}";
        }
        else if ( c.type == "APP_WINDOWS_MANAGEMENT" )
        {
            out += ",\"appWindowsManagement\":{\"action\":" + detail::json_escape ( c.detail ) + "}";
        }
        else if ( c.type == "KEYSTROKE" && !c.detail.empty () )
        {
            out += ",\"actionName\":" + detail::json_escape ( c.detail );
        }
        out += "}}";
    }
    out += "]}";
    return out;
}

inline unsigned dpi_from_options_plus ( double ratio, bool high_res )
{
    const double   clamped = std::clamp ( ratio, 0.0, 1.0 );
    const double   max_dpi = high_res ? 8000.0 : 4000.0;
    const double   raw     = 200.0 + clamped * ( max_dpi - 200.0 );
    const unsigned stepped = static_cast<unsigned> ( std::lround ( raw / 50.0 ) * 50.0 );
    return std::clamp ( stepped, 200u, high_res ? 8000u : 4000u );
}

inline unsigned smartshift_threshold_from_percent ( unsigned percent )
{
    return static_cast<unsigned> ( 50 + std::lround ( -46.0 * std::min ( percent, 100u ) / 100.0 ) );
}

} // namespace options_plus_import
