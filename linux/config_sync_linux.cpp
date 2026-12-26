#include "config_sync_linux.hpp"

#include "../configuration_backup.hpp"
#include "../flow/sha256.hpp"
#include "mapping.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <QByteArray>
#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <sstream>
#include <stdexcept>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <tuple>
#include <unistd.h>

namespace loo_linux::config_sync
{
namespace fs = std::filesystem;

namespace
{

constexpr char kOneDriveConfigName[] = "settings.logi";
constexpr char kOneDriveOldName[]    = "settings.previous.tmp";
constexpr char kOneDriveTempName[]   = ".settings-upload.tmp";
constexpr char kOneDriveLockName[]   = ".logi-sync-lock.tmp";

struct Fd
{
    int value{ -1 };
    explicit Fd ( int fd = -1 )
        : value ( fd )
    {
    }
    ~Fd ()
    {
        if ( value >= 0 )
            ::close ( value );
    }
    Fd ( const Fd& )            = delete;
    Fd& operator= ( const Fd& ) = delete;
    Fd ( Fd&& other ) noexcept
        : value ( other.value )
    {
        other.value = -1;
    }
    Fd& operator= ( Fd&& other ) noexcept
    {
        if ( this != &other )
        {
            if ( value >= 0 )
                ::close ( value );
            value       = other.value;
            other.value = -1;
        }
        return *this;
    }
};

std::string to_lower_ascii ( std::string_view s )
{
    std::string out ( s );
    for ( char& ch : out )
    {
        ch = static_cast<char> ( std::tolower ( static_cast<unsigned char> ( ch ) ) );
    }
    return out;
}

bool iequals_ascii ( std::string_view a, std::string_view b )
{
    return a.size () == b.size () && to_lower_ascii ( a ) == to_lower_ascii ( b );
}

std::string digest_lower ( std::span<const unsigned char> bytes )
{
    const auto raw = loo_flow::crypto::sha256_bytes (
        std::string_view ( reinterpret_cast<const char*> ( bytes.data () ), bytes.size () )
    );
    static constexpr char digits[] = "0123456789abcdef";
    std::string           out;
    out.reserve ( 64 );
    for ( unsigned char byte : raw )
    {
        out.push_back ( digits[ byte >> 4 ] );
        out.push_back ( digits[ byte & 15u ] );
    }
    return out;
}

std::string digest_lower ( std::string_view bytes )
{
    return digest_lower ( { reinterpret_cast<const unsigned char*> ( bytes.data () ), bytes.size () } );
}

std::string b64url ( std::span<const unsigned char> bytes )
{
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string           result;
    unsigned              bits = 0, acc = 0;
    for ( unsigned char b : bytes )
    {
        acc = ( acc << 8 ) | b;
        bits += 8;
        while ( bits >= 6 )
        {
            bits -= 6;
            result.push_back ( alphabet[ ( acc >> bits ) & 63u ] );
        }
    }
    if ( bits )
        result.push_back ( alphabet[ ( acc << ( 6u - bits ) ) & 63u ] );
    return result;
}

std::string field_checked ( std::string_view value )
{
    if ( value.size () > 32767 || value.find_first_of ( "\r\n" ) != std::string_view::npos
         || value.find ( '\0' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Invalid sync option" );
    }
    return std::string ( value );
}

void check_url ( std::string_view url )
{
    const auto scheme = url.find ( "://" );
    if ( scheme == std::string_view::npos )
        return;
    const auto authority = url.substr ( scheme + 3 );
    const auto host_part = authority.substr ( 0, authority.find_first_of ( "/?#" ) );
    if ( host_part.find ( '@' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Use the separate WebDAV username and password fields" );
    }
}

std::string endpoint_id ( const Options& options )
{
    std::string identity ( provider_name ( options.provider ) );
    identity += '\0';
    switch ( options.provider )
    {
    case Provider::webdav:
        check_url ( options.url );
        identity += field_checked ( options.url );
        identity += '\0';
        identity += field_checked ( options.user );
        break;
    case Provider::google_drive:
        identity += field_checked ( options.client_id );
        break;
    case Provider::onedrive:
    {
        const auto folder = options.folder.empty () ? onedrive_folder () : options.folder;
        // Baseline acknowledgement can run on the UI thread. Never stat a remote mount here.
        identity += field_checked ( fs::absolute ( folder ).lexically_normal ().string () );
        break;
    }
    }
    return digest_lower ( identity );
}

fs::path options_path ( const fs::path& mapping )
{
    auto path = fs::absolute ( mapping );
    path += ".sync-options";
    return path;
}

std::optional<std::string> read_text_file ( const fs::path& path, std::size_t limit )
{
    std::error_code ec;
    if ( !fs::exists ( path, ec ) )
        return std::nullopt;
    std::ifstream in ( path, std::ios::binary | std::ios::ate );
    const auto    end = in.tellg ();
    if ( !in || end < 0 || static_cast<std::uintmax_t> ( end ) > limit )
    {
        throw std::runtime_error ( "Invalid sync state or settings" );
    }
    std::string value ( static_cast<std::size_t> ( end ), '\0' );
    in.seekg ( 0 );
    if ( !value.empty () && !in.read ( value.data (), static_cast<std::streamsize> ( value.size () ) ) )
    {
        throw std::runtime_error ( "Cannot read sync state or settings" );
    }
    return value;
}

void write_atomic_file ( const fs::path& path, std::string_view text, mode_t mode = 0644 )
{
    std::error_code ec;
    if ( path.has_parent_path () )
        fs::create_directories ( path.parent_path (), ec );
    const auto  dir  = path.parent_path ();
    std::string tmpl = ( dir / ( path.filename ().string () + ".tmp.XXXXXX" ) ).string ();
    Fd          fd ( ::mkstemp ( tmpl.data () ) );
    if ( fd.value < 0 )
        throw std::runtime_error ( "Cannot create temporary sync file" );
    ::fchmod ( fd.value, mode );
    std::size_t off = 0;
    while ( off < text.size () )
    {
        const ssize_t n = ::write ( fd.value, text.data () + off, text.size () - off );
        if ( n < 0 )
        {
            if ( errno == EINTR )
                continue;
            ::unlink ( tmpl.c_str () );
            throw std::runtime_error ( "Cannot write temporary sync file" );
        }
        off += static_cast<std::size_t> ( n );
    }
    ::fsync ( fd.value );
    fd = Fd{};
    if ( ::rename ( tmpl.c_str (), path.c_str () ) != 0 )
    {
        ::unlink ( tmpl.c_str () );
        throw std::runtime_error ( "Cannot save sync state or settings" );
    }
}

struct State
{
    fs::path    path;
    fs::path    lock_path;
    Fd          lock_fd;
    std::string id, prior, local_digest, remote_digest;

    State ( const fs::path& mapping, const Options& options )
    {
        std::error_code ec;
        auto            file = fs::weakly_canonical ( fs::absolute ( mapping, ec ), ec );
        if ( ec )
            file = fs::absolute ( mapping, ec );
        auto identity = field_checked ( file.string () ) + std::string ( 1, '\0' ) + endpoint_id ( options );
        if ( options.provider == Provider::google_drive )
        {
            const auto account = drive::account_id ( { options.client_id, {} } );
            if ( account.empty () )
                throw std::runtime_error ( "Authorize a Google Drive account before syncing" );
            identity += '\0';
            identity += field_checked ( account );
        }
        id             = digest_lower ( identity );
        const auto dir = file.parent_path ();
        if ( !dir.empty () )
            fs::create_directories ( dir, ec );
        path      = dir / ( ".logi-sync-" + id + ".state" );
        lock_path = dir / ( ".logi-sync-" + id + ".lock" );
        lock_fd   = Fd ( ::open ( lock_path.c_str (), O_CREAT | O_RDWR | O_CLOEXEC, 0600 ) );
        if ( lock_fd.value < 0 || ::flock ( lock_fd.value, LOCK_EX | LOCK_NB ) != 0 )
        {
            throw std::runtime_error ( "Another sync is in progress" );
        }
    }

    State ( const State& )            = delete;
    State& operator= ( const State& ) = delete;

    void load ()
    {
        const auto previous = read_text_file ( path, 129 );
        if ( !previous )
            return;
        if ( previous->size () < 64 )
            throw std::runtime_error ( "Invalid sync baseline" );
        local_digest = previous->substr ( 0, 64 );
        if ( previous->size () == 64 )
        {
            remote_digest = local_digest;
        }
        else if ( previous->size () == 129 && ( *previous )[ 64 ] == '\n' )
        {
            remote_digest = previous->substr ( 65 );
        }
        else
        {
            throw std::runtime_error ( "Invalid sync baseline" );
        }
        const auto valid = [] ( const std::string& value )
        {
            return value.size () == 64 && value.find_first_not_of ( "0123456789abcdef" ) == std::string::npos;
        };
        if ( !valid ( local_digest ) || !valid ( remote_digest ) )
        {
            throw std::runtime_error ( "Invalid sync baseline" );
        }
        prior = local_digest + '\n' + remote_digest;
    }

    void remember ( const std::string& local, const std::string& remote ) const
    {
        const auto next = local + '\n' + remote;
        if ( next != prior )
            write_atomic_file ( path, next, 0600 );
    }
};

// Only global, device-independent single actions travel between machines.
// Profile names, comments, macros, local launch targets and ring data stay local.
struct MappingParts
{
    std::map<std::string, std::string> shared;
    std::set<std::string>              private_keys;
    std::string                        retained;
};
MappingParts split_mapping ( std::string_view source )
{
    MappingParts out;
    bool         global         = false;
    bool         pending_global = false;
    while ( !source.empty () )
    {
        const auto end  = source.find ( '\n' );
        const auto raw  = source.substr ( 0, end );
        source          = end == source.npos ? std::string_view{} : source.substr ( end + 1 );
        const auto line = trim ( raw );
        if ( line.starts_with ( "[" ) && line.ends_with ( "]" ) )
        {
            global         = normalized ( trim ( line.substr ( 1, line.size () - 2 ) ) ) == "global";
            pending_global = global;
            if ( global )
                continue;
        }
        if ( global && !line.empty () && line.front () != '#' && line.front () != ';' && line.front () != '[' )
        {
            const auto pos = line.find ( '=' );
            if ( pos != line.npos )
            {
                const auto                         name  = normalized ( trim ( line.substr ( 0, pos ) ) );
                const auto                         value = trim ( line.substr ( pos + 1 ) );
                static const std::set<std::string> allowed{
                    "0052",
                    "0053",
                    "0056",
                    "00c3",
                    "00c4",
                    "00c3.left",
                    "00c3.right",
                    "00c3.up",
                    "00c3.down",
                    "thumb.left",
                    "thumb.right",
                    "thumb.speed"
                };
                if ( allowed.contains ( name ) && value != "Ring" && !value.empty () && value.size () <= 80
                     && value.find_first_not_of ( "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+_-" )
                            == value.npos )
                {
                    // parse() has already checked the key names and speed bounds.
                    out.shared[ name ] = std::string ( value );
                    continue;
                }
                out.private_keys.insert ( name );
            }
        }
        if ( pending_global && !line.empty () && !line.starts_with ( "#" ) && !line.starts_with ( ";" ) )
        {
            out.retained += "[global]\n";
            pending_global = false;
        }
        out.retained += raw;
        out.retained += '\n';
    }
    return out;
}
std::string shared_text ( const MappingParts& parts, const std::set<std::string>& blocked = {} )
{
    std::string lines = "[global]\n";
    for ( const auto& [ name, value ] : parts.shared )
    {
        if ( blocked.contains ( name ) )
            continue;
        if ( name.starts_with ( "00c3." ) && !parts.shared.contains ( "00c3" ) )
            continue;
        lines += name + '=' + value + '\n';
    }
    return lines;
}
std::vector<unsigned char> portable ( std::span<const unsigned char> bytes )
{
    const std::string_view raw ( reinterpret_cast<const char*> ( bytes.data () ), bytes.size () );
    auto                   backup = loo_backup::decode ( raw );
    static_cast<void> ( parse ( backup.mappings ) );
    backup.mappings = shared_text ( split_mapping ( backup.mappings ) );
    static_cast<void> ( parse ( backup.mappings ) );
    const auto output = raw.starts_with ( loo_backup::marker ) ? loo_backup::encode ( backup ) : backup.mappings;
    return { output.begin (), output.end () };
}

void validate_package ( std::span<const unsigned char> data )
{
    if ( data.empty () || data.size () > max_bytes )
    {
        throw std::runtime_error ( "Invalid configuration sync package size" );
    }
    static_cast<void> ( loo_backup::decode ( { reinterpret_cast<const char*> ( data.data () ), data.size () } ) );
}

template <class Writer>
SyncResult reconcile ( State& state, std::span<const unsigned char> local, Remote remote, Mode mode, Writer write )
{
    const auto local_hash = digest_lower ( local );
    if ( remote.conflict )
    {
        if ( mode == Mode::sync )
            return { Status::conflict, {}, {}, {} };
        if ( mode == Mode::prefer_remote )
        {
            validate_package ( remote.bytes );
            if ( portable ( remote.bytes ) != remote.bytes )
                throw std::runtime_error ( "Cannot forward private settings" );
            write ( remote, std::span<const unsigned char>{ remote.bytes } );
            return { Status::download, std::move ( remote.bytes ), state.prior, state.id };
        }
    }
    const auto remote_hash = remote.exists ? digest_lower ( remote.bytes ) : std::string{};
    if ( !remote.conflict && remote.exists
         && ( local_hash == remote_hash
              || ( mode == Mode::sync && local_hash == state.local_digest && remote_hash == state.remote_digest ) ) )
    {
        state.remember ( local_hash, remote_hash );
        return { Status::unchanged, {}, {}, {} };
    }
    if ( mode == Mode::prefer_local
         || ( mode == Mode::sync
              && ( ( !remote.exists && state.prior.empty () )
                   || ( remote.exists && remote_hash == state.remote_digest ) ) ) )
    {
        write ( remote, local );
        state.remember ( local_hash, local_hash );
        return { Status::uploaded, {}, {}, {} };
    }
    if ( remote.exists
         && ( mode == Mode::prefer_remote || ( mode == Mode::sync && local_hash == state.local_digest ) ) )
    {
        validate_package ( remote.bytes );
        return { Status::download, std::move ( remote.bytes ), state.prior, state.id };
    }
    return { Status::conflict, {}, {}, {} };
}

bool strong_etag ( std::string_view tag )
{
    if ( tag.size () < 2 || tag.front () != '"' || tag.back () != '"' )
        return false;
    tag.remove_prefix ( 1 );
    tag.remove_suffix ( 1 );
    return std::ranges::all_of (
        tag,
        [] ( unsigned char ch )
        {
            return ch == 0x21 || ( ch >= 0x23 && ch <= 0x7e ) || ch >= 0x80;
        }
    );
}

[[noreturn]] void webdav_http_error ( unsigned status )
{
    if ( status == 412 )
    {
        throw std::runtime_error ( "WebDAV conflict (HTTP 412): the remote file changed; refresh before uploading" );
    }
    if ( status == 409 )
    {
        throw std::runtime_error ( "WebDAV conflict (HTTP 409): check the destination folder and refresh" );
    }
    throw std::runtime_error ( "WebDAV request failed (HTTP " + std::to_string ( status ) + ")" );
}

bool is_loopback_host ( std::string_view host )
{
    return host == "127.0.0.1" || host == "::1" || host == "[::1]" || iequals_ascii ( host, "localhost" );
}

std::string url_encode ( std::string_view value )
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string           out;
    for ( unsigned char c : value )
    {
        if ( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '-' || c == '.'
             || c == '_' || c == '~' )
        {
            out.push_back ( static_cast<char> ( c ) );
        }
        else
        {
            out.push_back ( '%' );
            out.push_back ( hex[ c >> 4 ] );
            out.push_back ( hex[ c & 15u ] );
        }
    }
    return out;
}

std::string b64_std ( std::string_view bytes )
{
    const QByteArray raw ( bytes.data (), static_cast<qsizetype> ( bytes.size () ) );
    return raw.toBase64 ().toStdString ();
}

std::string read_secret_unlocked ( std::string_view key, const fs::path& file )
{
    std::error_code ec;
    if ( !fs::exists ( file, ec ) )
        return {};
    struct stat st{};
    if ( ::lstat ( file.c_str (), &st ) != 0 || !S_ISREG ( st.st_mode ) || st.st_uid != ::getuid ()
         || ( st.st_mode & 077 ) != 0 )
    {
        throw std::runtime_error ( "Sync secrets file permissions must be 0600 owned by current user" );
    }
    std::ifstream in ( file, std::ios::binary );
    if ( !in )
        throw std::runtime_error ( "Cannot read sync secrets" );
    std::string line;
    while ( std::getline ( in, line ) )
    {
        if ( !line.empty () && line.back () == '\r' )
            line.pop_back ();
        const auto tab = line.find ( '\t' );
        if ( tab == std::string::npos )
            continue;
        if ( line.substr ( 0, tab ) == key )
        {
            const auto b64 = QByteArray::fromStdString ( line.substr ( tab + 1 ) );
            return QByteArray::fromBase64 ( b64 ).toStdString ();
        }
    }
    return {};
}

std::map<std::string, std::string> read_all_secrets ( const fs::path& file )
{
    std::map<std::string, std::string> out;
    std::error_code                    ec;
    if ( !fs::exists ( file, ec ) )
        return out;
    struct stat st{};
    if ( ::lstat ( file.c_str (), &st ) != 0 || !S_ISREG ( st.st_mode ) || st.st_uid != ::getuid ()
         || ( st.st_mode & 077 ) != 0 )
    {
        throw std::runtime_error ( "Sync secrets file permissions must be 0600 owned by current user" );
    }
    std::ifstream in ( file, std::ios::binary );
    if ( !in )
        throw std::runtime_error ( "Cannot read sync secrets" );
    std::string line;
    while ( std::getline ( in, line ) )
    {
        if ( !line.empty () && line.back () == '\r' )
            line.pop_back ();
        const auto tab = line.find ( '\t' );
        if ( tab == std::string::npos )
            continue;
        out[ line.substr ( 0, tab ) ] = line.substr ( tab + 1 );
    }
    return out;
}

void write_all_secrets ( const fs::path& file, const std::map<std::string, std::string>& entries )
{
    std::error_code ec;
    if ( file.has_parent_path () )
    {
        fs::create_directories ( file.parent_path (), ec );
        ::chmod ( file.parent_path ().c_str (), 0700 );
    }
    std::string serialized;
    for ( const auto& [ k, v ] : entries )
    {
        serialized += k;
        serialized.push_back ( '\t' );
        serialized += v;
        serialized.push_back ( '\n' );
    }
    write_atomic_file ( file, serialized, 0600 );
}

// OneDrive / local synced folder helpers
bool is_regular_directory_no_symlink ( const fs::path& p )
{
    std::error_code ec;
    if ( !p.is_absolute () )
        return false;
    if ( fs::is_symlink ( p, ec ) )
        return false;
    return fs::is_directory ( p, ec );
}

void verify_local_entry ( const fs::path& path, bool want_directory )
{
    struct stat st{};
    if ( ::lstat ( path.c_str (), &st ) != 0 )
    {
        throw std::runtime_error ( "Cannot inspect synced configuration path" );
    }
    if ( S_ISLNK ( st.st_mode ) )
    {
        throw std::runtime_error ( "Redirected symlink is not allowed in synced folder" );
    }
    if ( want_directory ? !S_ISDIR ( st.st_mode ) : !S_ISREG ( st.st_mode ) )
    {
        throw std::runtime_error ( "Unexpected file type in synced configuration folder" );
    }
}

fs::path onedrive_sync_folder ( const fs::path& root, bool create )
{
    if ( !is_regular_directory_no_symlink ( root ) )
    {
        throw std::runtime_error ( "OneDrive / local sync root is unavailable" );
    }
    const auto      folder = root / "Logi Options Open";
    std::error_code ec;
    if ( create && !fs::exists ( folder, ec ) )
    {
        if ( !fs::create_directory ( folder, ec ) && !fs::exists ( folder, ec ) )
        {
            throw std::runtime_error ( "Cannot create synced configuration folder" );
        }
    }
    if ( !fs::exists ( folder, ec ) )
    {
        if ( !create )
            return {};
        throw std::runtime_error ( "Synced configuration folder is missing" );
    }
    verify_local_entry ( folder, true );
    return folder;
}

Fd lock_onedrive_folder ( const fs::path& folder )
{
    const auto path     = folder / kOneDriveLockName;
    const auto deadline = std::chrono::steady_clock::now () + std::chrono::seconds ( 3 );
    for ( ;; )
    {
        Fd fd ( ::open ( path.c_str (), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600 ) );
        if ( fd.value >= 0 && ::flock ( fd.value, LOCK_EX | LOCK_NB ) == 0 )
        {
            return fd;
        }
        if ( std::chrono::steady_clock::now () >= deadline )
        {
            throw std::runtime_error ( "Cannot lock synced configuration folder" );
        }
        std::this_thread::sleep_for ( std::chrono::milliseconds ( 20 ) );
    }
}

void check_onedrive_conflicts ( const fs::path& folder )
{
    for ( const auto& item : fs::directory_iterator ( folder ) )
    {
        const auto name = to_lower_ascii ( item.path ().filename ().string () );
        if ( name == kOneDriveConfigName || name == kOneDriveLockName )
            continue;
        if ( name == kOneDriveOldName || name == kOneDriveTempName
             || ( name.starts_with ( "settings" )
                  && ( name.ends_with ( ".logi" ) || name.starts_with ( "settings.logi" ) ) ) )
        {
            throw std::runtime_error (
                "OneDrive conflict or interrupted save: inspect the preserved copies in Logi Options Open"
            );
        }
    }
}

Remote read_onedrive_file ( const fs::path& path )
{
    std::error_code ec;
    if ( !fs::exists ( path, ec ) )
        return {};
    verify_local_entry ( path, false );
    std::ifstream in ( path, std::ios::binary | std::ios::ate );
    if ( !in )
        throw std::runtime_error ( "Cannot read synced configuration" );
    const auto size = in.tellg ();
    if ( size < 0 || static_cast<std::uintmax_t> ( size ) > max_bytes )
    {
        throw std::runtime_error ( "Synced configuration exceeds the size limit" );
    }
    Remote remote;
    remote.exists = true;
    remote.bytes.resize ( static_cast<std::size_t> ( size ) );
    in.seekg ( 0 );
    if ( !remote.bytes.empty ()
         && !in.read (
             reinterpret_cast<char*> ( remote.bytes.data () ),
             static_cast<std::streamsize> ( remote.bytes.size () )
         ) )
    {
        throw std::runtime_error ( "Incomplete local synced configuration" );
    }
    return remote;
}

void stage_onedrive_file ( const fs::path& path, std::span<const unsigned char> bytes )
{
    Fd fd ( ::open ( path.c_str (), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0644 ) );
    if ( fd.value < 0 )
        throw std::runtime_error ( "Cannot create synced staging file" );
    std::size_t off = 0;
    while ( off < bytes.size () )
    {
        const ssize_t n = ::write ( fd.value, bytes.data () + off, bytes.size () - off );
        if ( n < 0 )
        {
            if ( errno == EINTR )
                continue;
            ::unlink ( path.c_str () );
            throw std::runtime_error ( "Failed to stage synced configuration" );
        }
        off += static_cast<std::size_t> ( n );
    }
    if ( ::fsync ( fd.value ) != 0 )
    {
        ::unlink ( path.c_str () );
        throw std::runtime_error ( "Failed to flush synced configuration" );
    }
}

} // namespace

std::string_view provider_name ( Provider provider )
{
    switch ( provider )
    {
    case Provider::onedrive:
        return "onedrive";
    case Provider::webdav:
        return "webdav";
    case Provider::google_drive:
        return "google_drive";
    }
    throw std::runtime_error ( "Unknown sync provider" );
}

Provider parse_provider ( std::string_view name )
{
    if ( name == "onedrive" || name == "folder" )
        return Provider::onedrive;
    if ( name == "webdav" )
        return Provider::webdav;
    if ( name == "google_drive" || name == "gdrive" || name == "drive" )
        return Provider::google_drive;
    throw std::runtime_error ( "Unknown sync provider: " + std::string ( name ) );
}

Mode parse_mode ( std::string_view name )
{
    if ( name == "sync" )
        return Mode::sync;
    if ( name == "prefer_local" || name == "local" )
        return Mode::prefer_local;
    if ( name == "prefer_remote" || name == "remote" )
        return Mode::prefer_remote;
    throw std::runtime_error ( "Unknown sync mode: " + std::string ( name ) );
}

std::string_view status_name ( Status status )
{
    switch ( status )
    {
    case Status::unchanged:
        return "unchanged";
    case Status::uploaded:
        return "uploaded";
    case Status::download:
        return "downloaded";
    case Status::conflict:
        return "conflict";
    }
    return "unchanged";
}

std::filesystem::path secrets_file_path ()
{
    if ( const char* override_path = std::getenv ( "LOGI_SYNC_SECRETS_PATH" ); override_path && *override_path )
    {
        return fs::path ( override_path );
    }
    if ( const char* xdg = std::getenv ( "XDG_CONFIG_HOME" ); xdg && *xdg )
    {
        return fs::path ( xdg ) / "logi-options-open" / ".sync-secrets";
    }
    if ( const char* home = std::getenv ( "HOME" ); home && *home )
    {
        return fs::path ( home ) / ".config" / "logi-options-open" / ".sync-secrets";
    }
    throw std::runtime_error ( "HOME or XDG_CONFIG_HOME is required for sync secrets" );
}

std::string read_secret ( std::string_view key )
{
    if ( key.empty () || key.size () > 1024 || key.find ( '\0' ) != std::string_view::npos
         || key.find ( '\t' ) != std::string_view::npos || key.find ( '\n' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Invalid credential identifier" );
    }
    return read_secret_unlocked ( key, secrets_file_path () );
}

void write_secret ( std::string_view key, std::string_view value )
{
    if ( key.empty () || key.size () > 1024 || key.find ( '\0' ) != std::string_view::npos
         || key.find ( '\t' ) != std::string_view::npos || key.find ( '\n' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Invalid credential identifier" );
    }
    if ( value.size () > 32768 )
        throw std::runtime_error ( "Credential exceeds size limit" );
    const auto file            = secrets_file_path ();
    auto       all             = read_all_secrets ( file );
    all[ std::string ( key ) ] = b64_std ( value );
    write_all_secrets ( file, all );
}

void erase_secret ( std::string_view key )
{
    if ( key.empty () || key.size () > 1024 || key.find ( '\0' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Invalid credential identifier" );
    }
    const auto      file = secrets_file_path ();
    std::error_code ec;
    if ( !fs::exists ( file, ec ) )
        return;
    auto all = read_all_secrets ( file );
    if ( all.erase ( std::string ( key ) ) > 0 )
    {
        write_all_secrets ( file, all );
    }
}

HttpReply request (
    std::string_view               method,
    std::string_view               url,
    std::string_view               headers,
    std::span<const unsigned char> body,
    std::string_view               user,
    std::string_view               password
)
{
    if ( body.size () > max_bytes + 8192 || url.size () > 8192 || url.empty ()
         || url.find_first_of ( "#\r\n" ) != std::string_view::npos || url.find ( '\0' ) != std::string_view::npos
         || url.find ( '\\' ) != std::string_view::npos )
    {
        throw std::runtime_error ( "Invalid sync URL or request size" );
    }

    const QUrl parsed ( QString::fromUtf8 ( url.data (), static_cast<qsizetype> ( url.size () ) ), QUrl::StrictMode );
    if ( !parsed.isValid () || parsed.host ().isEmpty () || !parsed.userName ().isEmpty ()
         || !parsed.password ().isEmpty () )
    {
        throw std::runtime_error ( "Invalid sync URL" );
    }
    const std::string scheme = to_lower_ascii ( parsed.scheme ().toStdString () );
    const std::string host   = parsed.host ().toStdString ();
    if ( scheme != "https" && !( scheme == "http" && is_loopback_host ( host ) ) )
    {
        throw std::runtime_error ( "Sync requires HTTPS" );
    }

    int                               dummy_argc   = 1;
    char                              dummy_arg0[] = "logi-cli";
    char*                             dummy_argv[] = { dummy_arg0, nullptr };
    std::unique_ptr<QCoreApplication> temp_app;
    if ( !QCoreApplication::instance () )
    {
        temp_app = std::make_unique<QCoreApplication> ( dummy_argc, dummy_argv );
    }

    QNetworkAccessManager nam;

    auto send_once = [ & ] ( const QByteArray& auth_header, std::string& www_auth_out ) -> HttpReply
    {
        QNetworkRequest req ( parsed );
        req.setAttribute ( QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy );
        req.setAttribute ( QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual );
        req.setAttribute ( QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual );
        req.setHeader ( QNetworkRequest::UserAgentHeader, QStringLiteral ( "LogiOptionsOpen/1" ) );

        // Parse CRLF-separated request headers
        std::string_view rem = headers;
        while ( !rem.empty () )
        {
            const auto nl   = rem.find ( '\n' );
            auto       line = rem.substr ( 0, nl );
            rem             = ( nl == std::string_view::npos ) ? std::string_view{} : rem.substr ( nl + 1 );
            if ( !line.empty () && line.back () == '\r' )
                line.remove_suffix ( 1 );
            if ( line.empty () )
                continue;
            const auto colon = line.find ( ':' );
            if ( colon == std::string_view::npos )
                continue;
            auto k = line.substr ( 0, colon );
            auto v = line.substr ( colon + 1 );
            while ( !v.empty () && ( v.front () == ' ' || v.front () == '\t' ) )
                v.remove_prefix ( 1 );
            req.setRawHeader (
                QByteArray ( k.data (), static_cast<qsizetype> ( k.size () ) ),
                QByteArray ( v.data (), static_cast<qsizetype> ( v.size () ) )
            );
        }
        if ( !auth_header.isEmpty () )
        {
            req.setRawHeader ( "Authorization", auth_header );
        }

        const QByteArray body_bytes = body.empty () ? QByteArray ()
                                                    : QByteArray (
                                                          reinterpret_cast<const char*> ( body.data () ),
                                                          static_cast<qsizetype> ( body.size () )
                                                      );
        const QByteArray verb ( method.data (), static_cast<qsizetype> ( method.size () ) );

        QEventLoop loop;
        QTimer     timeout_timer;
        timeout_timer.setSingleShot ( true );
        timeout_timer.setInterval ( 15000 );

        QNetworkReply* reply = nam.sendCustomRequest ( req, verb, body_bytes );
        HttpReply      out;
        bool           oversized = false;
        bool           timed_out = false;

        QObject::connect (
            &timeout_timer,
            &QTimer::timeout,
            reply,
            [ & ]
            {
                timed_out = true;
                reply->abort ();
            }
        );
        QObject::connect (
            reply,
            &QNetworkReply::readyRead,
            reply,
            [ & ]
            {
                const QByteArray chunk = reply->readAll ();
                if ( out.bytes.size () + static_cast<std::size_t> ( chunk.size () ) > max_bytes )
                {
                    oversized = true;
                    reply->abort ();
                    return;
                }
                out.bytes.insert (
                    out.bytes.end (),
                    reinterpret_cast<const unsigned char*> ( chunk.constData () ),
                    reinterpret_cast<const unsigned char*> ( chunk.constData () ) + chunk.size ()
                );
            }
        );
        QObject::connect ( reply, &QNetworkReply::finished, &loop, &QEventLoop::quit );

        timeout_timer.start ();
        loop.exec ();
        timeout_timer.stop ();

        if ( !oversized && reply->bytesAvailable () > 0 )
        {
            const QByteArray chunk = reply->readAll ();
            if ( out.bytes.size () + static_cast<std::size_t> ( chunk.size () ) > max_bytes )
            {
                oversized = true;
            }
            else
            {
                out.bytes.insert (
                    out.bytes.end (),
                    reinterpret_cast<const unsigned char*> ( chunk.constData () ),
                    reinterpret_cast<const unsigned char*> ( chunk.constData () ) + chunk.size ()
                );
            }
        }

        const QVariant status_var = reply->attribute ( QNetworkRequest::HttpStatusCodeAttribute );
        const auto     net_err    = reply->error ();
        if ( status_var.isValid () )
        {
            out.status = static_cast<unsigned> ( status_var.toInt () );
        }
        std::string etags;
        for ( const auto& pair : reply->rawHeaderPairs () )
        {
            const std::string hname = to_lower_ascii (
                std::string_view ( pair.first.constData (), static_cast<std::size_t> ( pair.first.size () ) )
            );
            if ( hname == "etag" )
            {
                if ( !etags.empty () )
                    etags += ", ";
                etags.append ( pair.second.constData (), static_cast<std::size_t> ( pair.second.size () ) );
            }
            else if ( hname == "www-authenticate" )
            {
                www_auth_out.assign ( pair.second.constData (), static_cast<std::size_t> ( pair.second.size () ) );
            }
        }
        out.etag = std::move ( etags );
        reply->deleteLater ();

        if ( oversized )
            throw std::runtime_error ( "Sync response exceeds size limit" );
        if ( timed_out )
            throw std::runtime_error ( "Network request timed out" );
        if ( !status_var.isValid () && net_err != QNetworkReply::NoError )
        {
            throw std::runtime_error (
                "Network request failed (" + std::to_string ( static_cast<int> ( net_err ) ) + ")"
            );
        }
        return out;
    };

    std::string www_auth;
    HttpReply   result = send_once ( {}, www_auth );
    if ( result.status == 401 && !user.empty () )
    {
        const auto lower_auth = to_lower_ascii ( www_auth );
        if ( lower_auth.starts_with ( "basic" ) )
        {
            std::string creds;
            creds.reserve ( user.size () + 1 + password.size () );
            creds.append ( user );
            creds.push_back ( ':' );
            creds.append ( password );
            const QByteArray encoded =
                QByteArray ( creds.data (), static_cast<qsizetype> ( creds.size () ) ).toBase64 ();
            std::fill ( creds.begin (), creds.end (), '\0' );
            www_auth.clear ();
            result = send_once ( "Basic " + encoded, www_auth );
        }
    }
    return result;
}

Remote read_webdav ( const WebDav& endpoint )
{
    auto reply = request ( "GET", endpoint.url, "Cache-Control: no-cache\r\n", {}, endpoint.user, endpoint.password );
    if ( reply.status == 404 )
        return {};
    if ( reply.status != 200 )
        webdav_http_error ( reply.status );
    if ( !strong_etag ( reply.etag ) )
        reply.etag.clear ();
    return { std::move ( reply.bytes ), std::move ( reply.etag ), true, false };
}

void write_webdav (
    const WebDav&                  endpoint,
    std::span<const unsigned char> bytes,
    const std::string&             expected_etag,
    bool                           create
)
{
    if ( bytes.size () > max_bytes )
    {
        throw std::runtime_error ( "WebDAV upload exceeds the configuration size limit" );
    }
    std::string headers = "Content-Type: application/octet-stream\r\n";
    if ( create )
    {
        if ( !expected_etag.empty () )
            throw std::runtime_error ( "WebDAV create requires an absent remote file" );
        headers += "If-None-Match: *\r\n";
    }
    else
    {
        if ( !strong_etag ( expected_etag ) )
        {
            throw std::runtime_error ( "A strong WebDAV ETag is required to replace the remote file" );
        }
        headers += "If-Match: " + expected_etag + "\r\n";
    }
    const auto reply = request ( "PUT", endpoint.url, headers, bytes, endpoint.user, endpoint.password );
    if ( reply.status != 200 && reply.status != 201 && reply.status != 204 )
    {
        webdav_http_error ( reply.status );
    }
}

std::filesystem::path onedrive_folder ()
{
    for ( const char* var : { "LOGI_ONEDRIVE_FOLDER", "OneDrive", "OneDriveConsumer", "OneDriveCommercial" } )
    {
        if ( const char* val = std::getenv ( var ); val && *val )
        {
            const fs::path p ( val );
            if ( is_regular_directory_no_symlink ( p ) )
                return p;
        }
    }
    if ( const char* home = std::getenv ( "HOME" ); home && *home )
    {
        for ( const char* sub : { "OneDrive", "Google Drive" } )
        {
            const fs::path p = fs::path ( home ) / sub;
            if ( is_regular_directory_no_symlink ( p ) )
                return p;
        }
    }
    return {};
}

Remote read_onedrive ( const std::filesystem::path& root )
{
    const auto folder = onedrive_sync_folder ( root, false );
    if ( folder.empty () )
        return {};
    Fd lock = lock_onedrive_folder ( folder );
    check_onedrive_conflicts ( folder );
    return read_onedrive_file ( folder / kOneDriveConfigName );
}

void write_onedrive ( const std::filesystem::path& root, std::span<const unsigned char> bytes, const Remote& expected )
{
    if ( bytes.size () > max_bytes )
    {
        throw std::runtime_error ( "Synced folder upload exceeds the configuration size limit" );
    }
    const auto folder = onedrive_sync_folder ( root, true );
    Fd         lock   = lock_onedrive_folder ( folder );
    check_onedrive_conflicts ( folder );
    const auto path   = folder / kOneDriveConfigName;
    const auto staged = folder / kOneDriveTempName;
    const auto old    = folder / kOneDriveOldName;

    const auto before = read_onedrive_file ( path );
    if ( before.exists != expected.exists || ( before.exists && before.bytes != expected.bytes ) )
    {
        throw std::runtime_error ( "Synced configuration changed since the last read; both versions preserved" );
    }
    if ( before.exists && std::ranges::equal ( before.bytes, bytes ) )
        return;

    stage_onedrive_file ( staged, bytes );
    if ( !before.exists )
    {
        std::error_code ec;
        if ( fs::exists ( path, ec ) )
        {
            ::unlink ( staged.c_str () );
            throw std::runtime_error ( "Another file appeared in the synced folder" );
        }
        if ( ::rename ( staged.c_str (), path.c_str () ) != 0 )
        {
            ::unlink ( staged.c_str () );
            throw std::runtime_error ( "Synced folder commit failed" );
        }
        return;
    }

    // Preserve previous bytes briefly to detect concurrent replacement, matching Windows ReplaceFileW semantics.
    if ( ::link ( path.c_str (), old.c_str () ) != 0 && errno != EEXIST )
    {
        ::unlink ( staged.c_str () );
        throw std::runtime_error ( "Cannot preserve previous synced configuration" );
    }
    if ( ::rename ( staged.c_str (), path.c_str () ) != 0 )
    {
        ::unlink ( staged.c_str () );
        throw std::runtime_error ( "Replace synced configuration failed; staged copies preserved" );
    }
    const auto displaced = read_onedrive_file ( old );
    if ( displaced.bytes != expected.bytes )
    {
        throw std::runtime_error ( "Concurrent synced replacement: previous and incoming copies preserved" );
    }
    ::unlink ( old.c_str () );
}

namespace drive
{
namespace
{
constexpr std::string_view kScope  = "https://www.googleapis.com/auth/drive.appdata";
constexpr std::string_view kApi    = "https://www.googleapis.com/drive/v3/files";
constexpr std::string_view kUpload = "https://www.googleapis.com/upload/drive/v3/files?uploadType=multipart&fields=id";
constexpr std::string_view kAnchorName = "logi-options-open-anchor-v1";
constexpr std::string_view kFileName   = "logi-options-open-config-v1";

void require ( bool ok, const char* msg )
{
    if ( !ok )
        throw std::runtime_error ( msg );
}

bool is_alnum_ascii ( unsigned char c )
{
    return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' );
}

bool valid_id ( std::string_view id )
{
    return !id.empty () && id.size () <= 160
        && std::ranges::all_of (
            id,
            [] ( unsigned char c )
            {
                return is_alnum_ascii ( c ) || c == '-' || c == '_';
            }
        );
}

std::string secret_key ( const Client& client )
{
    require (
        client.id.ends_with ( ".apps.googleusercontent.com" ) && client.id.size () <= 256
            && std::ranges::all_of (
                client.id,
                [] ( unsigned char c )
                {
                    return is_alnum_ascii ( c ) || c == '.' || c == '-' || c == '_';
                }
            ),
        "Configure a Google Desktop app OAuth client ID first."
    );
    return "drive-refresh/" + client.id;
}

std::string random_code ()
{
    std::array<unsigned char, 32> bytes{};
    Fd                            urandom ( ::open ( "/dev/urandom", O_RDONLY | O_CLOEXEC ) );
    require ( urandom.value >= 0, "Cannot open /dev/urandom" );
    std::size_t off = 0;
    while ( off < bytes.size () )
    {
        const ssize_t n = ::read ( urandom.value, bytes.data () + off, bytes.size () - off );
        require ( n > 0, "Failed to read secure random bytes" );
        off += static_cast<std::size_t> ( n );
    }
    return b64url ( bytes );
}

std::string challenge ( std::string_view verifier )
{
    const auto hash = loo_flow::crypto::sha256_bytes ( verifier );
    return b64url ( hash );
}

std::string hash_b64 ( std::span<const unsigned char> bytes )
{
    const auto hash = loo_flow::crypto::sha256_bytes (
        std::string_view ( reinterpret_cast<const char*> ( bytes.data () ), bytes.size () )
    );
    return b64url ( hash );
}

QJsonObject parse_json_obj ( const std::vector<unsigned char>& bytes )
{
    QJsonParseError err{};
    const auto      doc = QJsonDocument::fromJson (
        QByteArray ( reinterpret_cast<const char*> ( bytes.data () ), static_cast<qsizetype> ( bytes.size () ) ),
        &err
    );
    require ( err.error == QJsonParseError::NoError && doc.isObject (), "Invalid JSON returned by Google Drive." );
    return doc.object ();
}

std::string json_str ( const QJsonObject& obj, const char* key, bool required = true )
{
    const auto val = obj.value ( QLatin1String ( key ) );
    if ( !val.isString () )
    {
        require ( !required, "Google omitted a required value." );
        return {};
    }
    const std::string text = val.toString ().toStdString ();
    require ( !required || !text.empty (), "Google omitted a required value." );
    return text;
}

void http_ok ( const HttpReply& reply )
{
    if ( reply.status == 401 )
        throw std::runtime_error ( "Google Drive authorization no longer works. Connect again." );
    if ( reply.status == 403 )
    {
        throw std::runtime_error (
            "Google Drive denied access. Check that the Drive API is enabled for this Desktop OAuth client."
        );
    }
    if ( reply.status == 409 || reply.status == 412 )
    {
        throw std::runtime_error ( "Google Drive conflict. Read the latest cloud configuration before writing." );
    }
    if ( reply.status < 200 || reply.status >= 300 )
    {
        throw std::runtime_error ( "Google Drive returned HTTP " + std::to_string ( reply.status ) + "." );
    }
}

QJsonObject response_obj ( HttpReply reply )
{
    http_ok ( reply );
    return parse_json_obj ( reply.bytes );
}

std::string identifier ( const QJsonObject& obj, const char* key )
{
    const auto id = json_str ( obj, key );
    require ( valid_id ( id ), "Drive returned an invalid file identifier." );
    return id;
}

std::string bearer ( const QJsonObject& token )
{
    const auto access = json_str ( token, "access_token" );
    require (
        std::ranges::all_of (
            access,
            [] ( unsigned char c )
            {
                return c > 32 && c < 127;
            }
        ),
        "Invalid Google access token."
    );
    return "Authorization: Bearer " + access + "\r\n";
}

QJsonObject token_exchange ( const Client& client, std::string parameters )
{
    parameters += "&client_id=" + url_encode ( client.id );
    if ( !client.secret.empty () )
        parameters += "&client_secret=" + url_encode ( client.secret );
    const std::span<const unsigned char> body (
        reinterpret_cast<const unsigned char*> ( parameters.data () ),
        parameters.size ()
    );
    const auto reply = request (
        "POST",
        "https://oauth2.googleapis.com/token",
        "Content-Type: application/x-www-form-urlencoded\r\n",
        body
    );
    if ( reply.status != 200 )
    {
        if ( reply.status == 400 || reply.status == 401 )
        {
            const auto err = json_str ( parse_json_obj ( reply.bytes ), "error", false );
            if ( err == "invalid_grant" )
            {
                throw std::runtime_error ( "Google authorization expired or was revoked. Connect Google Drive again." );
            }
            if ( err == "invalid_client" )
            {
                throw std::runtime_error ( "Google rejected the Desktop OAuth client ID or client secret." );
            }
        }
        throw std::runtime_error ( "Google token exchange failed (HTTP " + std::to_string ( reply.status ) + ")." );
    }
    const auto obj     = parse_json_obj ( reply.bytes );
    const auto granted = json_str ( obj, "scope", false );
    require ( granted.empty () || granted == kScope, "Google returned an unexpected authorization scope." );
    require (
        iequals_ascii ( json_str ( obj, "token_type" ), "Bearer" ),
        "Google returned an unsupported token type."
    );
    return obj;
}

void save_grant ( std::string_view key, std::string_view account, std::string_view refresh )
{
    require (
        valid_id ( account ) && !refresh.empty ()
            && std::ranges::all_of (
                refresh,
                [] ( unsigned char c )
                {
                    return c > 32 && c < 127;
                }
            ),
        "Invalid Google authorization grant."
    );
    write_secret ( key, std::string ( account ) + "\n" + std::string ( refresh ) );
}

struct GrantLock
{
    Fd fd;
    explicit GrantLock ( const Client& client )
    {
        const auto      sfile = secrets_file_path ();
        std::error_code ec;
        if ( sfile.has_parent_path () )
            fs::create_directories ( sfile.parent_path (), ec );
        const auto lock = sfile.parent_path () / ( ".drive-grant-" + digest_lower ( client.id ) + ".lock" );
        fd              = Fd ( ::open ( lock.c_str (), O_CREAT | O_RDWR | O_CLOEXEC, 0600 ) );
        require ( fd.value >= 0, "Cannot lock Google Drive credentials." );
        const auto deadline = std::chrono::steady_clock::now () + std::chrono::seconds ( 30 );
        while ( ::flock ( fd.value, LOCK_EX | LOCK_NB ) != 0 )
        {
            if ( std::chrono::steady_clock::now () >= deadline )
            {
                throw std::runtime_error ( "Another Google Drive authorization is busy." );
            }
            std::this_thread::sleep_for ( std::chrono::milliseconds ( 20 ) );
        }
    }
};

struct Access
{
    std::string header;
    std::string account;
};

Access access_header ( const Client& client )
{
    const auto key = secret_key ( client );
    GrantLock  lock ( client );
    const auto grant = read_secret ( key );
    const auto split = grant.find ( '\n' );
    require ( split != std::string::npos && split + 1 < grant.size (), "Connect Google Drive before synchronizing." );
    const auto refresh = grant.substr ( split + 1 );
    const auto token   = token_exchange ( client, "grant_type=refresh_token&refresh_token=" + url_encode ( refresh ) );
    const auto updated = json_str ( token, "refresh_token", false );
    if ( !updated.empty () && updated != refresh )
    {
        save_grant ( key, std::string_view ( grant ).substr ( 0, split ), updated );
    }
    return { bearer ( token ), grant.substr ( 0, split ) };
}

struct Node
{
    std::string id, next, generation, digest, accepted;
};
struct Branch
{
    std::string id, created;
    Node        head;
};
struct DriveState
{
    Branch      primary;
    std::string others, tag;
    bool        conflict{ false };
};

std::string generated ( std::string_view auth )
{
    const auto obj = response_obj (
        request ( "GET", std::string ( kApi ) + "/generateIds?count=1&space=appDataFolder&type=files", auth )
    );
    const auto ids = obj.value ( QStringLiteral ( "ids" ) ).toArray ();
    require ( !ids.isEmpty () && ids.first ().isString (), "Drive returned an invalid generated ID." );
    const std::string id = ids.first ().toString ().toStdString ();
    require ( valid_id ( id ), "Drive returned an invalid generated ID." );
    return id;
}

std::vector<QJsonObject> find_files (
    std::string_view auth,
    std::string_view search,
    std::string_view order = {},
    bool             one   = false
)
{
    std::string base = std::string ( kApi ) + "?spaces=appDataFolder&fields="
                     + url_encode ( "nextPageToken,incompleteSearch,files(id,name,createdTime,appProperties)" )
                     + "&q=" + url_encode ( search ) + "&pageSize=" + ( one ? "1" : "100" );
    if ( !order.empty () )
        base += "&orderBy=" + url_encode ( order );
    std::string              page;
    std::vector<QJsonObject> out;
    std::vector<std::string> pages;
    do
    {
        const std::string url = base + ( page.empty () ? "" : "&pageToken=" + url_encode ( page ) );
        const auto        obj = response_obj ( request ( "GET", url, auth ) );
        require (
            !obj.value ( QStringLiteral ( "incompleteSearch" ) ).toBool ( false ),
            "Drive returned an incomplete search. Retry synchronization."
        );
        const auto rows = obj.value ( QStringLiteral ( "files" ) ).toArray ();
        for ( const auto& row : rows )
        {
            require ( row.isObject (), "Invalid JSON returned by Google Drive." );
            out.push_back ( row.toObject () );
        }
        if ( one && !out.empty () )
            break;
        page = json_str ( obj, "nextPageToken", false );
        if ( !page.empty () )
        {
            require ( std::ranges::find ( pages, page ) == pages.end (), "Drive repeated a page token." );
            pages.push_back ( page );
        }
    }
    while ( !page.empty () );
    return out;
}

Node parse_node ( const QJsonObject& obj, std::string_view root )
{
    Node       n;
    const auto props = obj.value ( QStringLiteral ( "appProperties" ) ).toObject ();
    require ( identifier ( props, "root" ) == root, "Drive snapshot belongs to a different configuration." );
    n.id         = identifier ( obj, "id" );
    n.next       = identifier ( props, "next" );
    n.digest     = json_str ( props, "digest" );
    n.accepted   = json_str ( props, "accepted", false );
    n.generation = json_str ( obj, "name" );
    require (
        n.generation.size () == kFileName.size () + 1 + 16
            && n.generation.starts_with ( std::string ( kFileName ) + "-" )
            && std::ranges::all_of (
                std::string_view ( n.generation ).substr ( kFileName.size () + 1 ),
                [] ( unsigned char c )
                {
                    return c >= '0' && c <= '9';
                }
            ),
        "Invalid Drive snapshot generation."
    );
    return n;
}

std::string next_name ( const Node& last )
{
    unsigned long long value = last.id.empty () ? 0 : std::stoull ( last.generation.substr ( kFileName.size () + 1 ) );
    require ( value < 9999999999999999ULL, "Google Drive snapshot limit reached." );
    auto number = std::to_string ( value + 1 );
    return std::string ( kFileName ) + "-" + std::string ( 16 - number.size (), '0' ) + number;
}

DriveState current ( std::string_view auth )
{
    const auto          found = find_files ( auth, "trashed = false and name = '" + std::string ( kAnchorName ) + "'" );
    std::vector<Branch> branches;
    for ( const auto& obj : found )
    {
        Branch branch{ identifier ( obj, "id" ), json_str ( obj, "createdTime" ), {} };
        branch.head.next  = identifier ( obj.value ( QStringLiteral ( "appProperties" ) ).toObject (), "next" );
        const auto latest = find_files (
            auth,
            "trashed = false and appProperties has { key='root' and value='" + branch.id + "' }",
            "name desc",
            true
        );
        if ( !latest.empty () )
            branch.head = parse_node ( latest.front (), branch.id );
        for ( unsigned hop = 0;; ++hop )
        {
            require ( hop < 32, "Drive is changing during synchronization. Retry." );
            auto reply = request (
                "GET",
                std::string ( kApi ) + "/" + branch.head.next + "?fields=id,name,appProperties",
                auth
            );
            if ( reply.status == 404 )
                break;
            auto child = parse_node ( response_obj ( std::move ( reply ) ), branch.id );
            require (
                child.id == branch.head.next && child.generation == next_name ( branch.head ),
                "Invalid Drive snapshot chain."
            );
            branch.head = std::move ( child );
        }
        branches.push_back ( std::move ( branch ) );
    }
    if ( branches.empty () )
        return {};
    std::ranges::sort (
        branches,
        [] ( const Branch& a, const Branch& b )
        {
            if ( a.head.id.empty () != b.head.id.empty () )
                return !a.head.id.empty ();
            return std::tie ( a.created, a.id ) < std::tie ( b.created, b.id );
        }
    );
    DriveState state;
    state.primary = branches.front ();
    std::string siblings;
    for ( std::size_t i = 1; i < branches.size (); ++i )
    {
        if ( !branches[ i ].head.id.empty () )
        {
            siblings += branches[ i ].id + ":" + branches[ i ].head.id + "\n";
            if ( branches[ i ].head.digest != state.primary.head.digest )
                state.conflict = true;
        }
    }
    if ( !siblings.empty () )
    {
        state.others = hash_b64 ( { reinterpret_cast<const unsigned char*> ( siblings.data () ), siblings.size () } );
    }
    state.conflict = state.conflict && state.primary.head.accepted != state.others;
    if ( !state.primary.head.id.empty () )
    {
        state.tag = state.primary.id + ":" + state.primary.head.id + ":" + state.others;
    }
    return state;
}

void create_anchor ( std::string_view auth )
{
    const auto        next = generated ( auth );
    const std::string json = "{\"name\":\"" + std::string ( kAnchorName )
                           + "\",\"parents\":[\"appDataFolder\"],\"appProperties\":{\"next\":\"" + next + "\"}}";
    const std::span<const unsigned char> body ( reinterpret_cast<const unsigned char*> ( json.data () ), json.size () );
    const auto                           reply = request (
        "POST",
        std::string ( kApi ) + "?fields=id",
        std::string ( auth ) + "Content-Type: application/json; charset=UTF-8\r\n",
        body
    );
    const auto obj = response_obj ( std::move ( reply ) );
    identifier ( obj, "id" );
}

void create_snapshot ( std::string_view auth, const DriveState& state, std::span<const unsigned char> bytes )
{
    const auto        next     = generated ( auth );
    const auto&       branch   = state.primary;
    const std::string metadata = "{\"id\":\"" + branch.head.next + "\",\"name\":\"" + next_name ( branch.head )
                               + "\",\"parents\":[\"appDataFolder\"],\"mimeType\":\"application/octet-stream\","
                                 "\"appProperties\":{\"root\":\""
                               + branch.id + "\",\"next\":\"" + next + "\",\"digest\":\"" + hash_b64 ( bytes )
                               + "\",\"accepted\":\"" + state.others + "\"}}";
    const std::string boundary = "LogiOpen-" + random_code ();
    const std::string prefix = "--" + boundary + "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n" + metadata
                             + "\r\n--" + boundary + "\r\nContent-Type: application/octet-stream\r\n\r\n";
    const std::string tail   = "\r\n--" + boundary + "--\r\n";
    std::vector<unsigned char> body;
    body.reserve ( prefix.size () + bytes.size () + tail.size () );
    body.insert ( body.end (), prefix.begin (), prefix.end () );
    body.insert ( body.end (), bytes.begin (), bytes.end () );
    body.insert ( body.end (), tail.begin (), tail.end () );
    const auto reply = request (
        "POST",
        kUpload,
        std::string ( auth ) + "Content-Type: multipart/related; boundary=" + boundary + "\r\n",
        body
    );
    const auto obj = response_obj ( std::move ( reply ) );
    require ( identifier ( obj, "id" ) == branch.head.next, "Drive returned a different snapshot ID." );
}

int nibble ( char c )
{
    if ( c >= '0' && c <= '9' )
        return c - '0';
    if ( c >= 'a' && c <= 'f' )
        return c - 'a' + 10;
    if ( c >= 'A' && c <= 'F' )
        return c - 'A' + 10;
    return -1;
}

std::optional<std::string> decoded_query_component ( std::string_view v )
{
    std::string s;
    for ( std::size_t i = 0; i < v.size (); ++i )
    {
        char c = v[ i ];
        if ( c == '%' )
        {
            if ( i + 2 >= v.size () )
                return std::nullopt;
            const int a = nibble ( v[ i + 1 ] ), b = nibble ( v[ i + 2 ] );
            if ( a < 0 || b < 0 )
                return std::nullopt;
            c = static_cast<char> ( ( a << 4 ) | b );
            i += 2;
        }
        else if ( c == '+' )
        {
            c = ' ';
        }
        if ( static_cast<unsigned char> ( c ) < 32 || c == 127 )
            return std::nullopt;
        s.push_back ( c );
    }
    return s;
}

struct Callback
{
    std::string code;
    bool        denied{ false };
};

std::optional<Callback> parse_callback ( std::string_view request_text, std::string_view state, std::string_view host )
{
    const auto end = request_text.find ( "\r\n" );
    if ( end == std::string_view::npos )
        return std::nullopt;
    const auto line = request_text.substr ( 0, end );
    if ( !line.starts_with ( "GET /?" ) || !line.ends_with ( " HTTP/1.1" ) )
        return std::nullopt;
    auto headers = request_text.substr ( end + 2 );
    bool host_ok = false;
    while ( !headers.empty () )
    {
        const auto e = headers.find ( "\r\n" );
        if ( e == std::string_view::npos || e == 0 )
            break;
        auto h = headers.substr ( 0, e );
        headers.remove_prefix ( e + 2 );
        if ( h.size () >= 5 && iequals_ascii ( h.substr ( 0, 5 ), "Host:" ) )
        {
            h.remove_prefix ( 5 );
            while ( !h.empty () && ( h.front () == ' ' || h.front () == '\t' ) )
                h.remove_prefix ( 1 );
            if ( host_ok || h != host )
                return std::nullopt;
            host_ok = true;
        }
    }
    if ( !host_ok )
        return std::nullopt;
    std::map<std::string, std::string> fields;
    auto                               query = line.substr ( 6, line.size () - 6 - 9 );
    while ( !query.empty () )
    {
        const auto sep  = query.find ( '&' );
        const auto part = query.substr ( 0, sep );
        const auto eq   = part.find ( '=' );
        if ( eq == std::string_view::npos )
            return std::nullopt;
        auto k = decoded_query_component ( part.substr ( 0, eq ) );
        auto v = decoded_query_component ( part.substr ( eq + 1 ) );
        if ( !k || !v || !fields.emplace ( *k, *v ).second )
            return std::nullopt;
        if ( sep == std::string_view::npos )
            break;
        query.remove_prefix ( sep + 1 );
    }
    if ( fields[ "state" ] != state )
        return std::nullopt;
    if ( !fields[ "error" ].empty () )
        return Callback{ {}, true };
    if ( fields[ "code" ].empty () )
        return std::nullopt;
    return Callback{ fields[ "code" ], false };
}

struct LoopbackListener
{
    Fd          sock{ ::socket ( AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP ) };
    std::string host;
    std::string redirect;

    LoopbackListener ()
    {
        require ( sock.value >= 0, "Cannot create OAuth callback socket." );
        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_addr.s_addr = htonl ( INADDR_LOOPBACK );
        require (
            ::bind ( sock.value, reinterpret_cast<sockaddr*> ( &addr ), sizeof ( addr ) ) == 0
                && ::listen ( sock.value, 4 ) == 0,
            "Cannot listen for Google authorization on loopback."
        );
        socklen_t len = sizeof ( addr );
        require (
            ::getsockname ( sock.value, reinterpret_cast<sockaddr*> ( &addr ), &len ) == 0,
            "Cannot read loopback port."
        );
        host     = "127.0.0.1:" + std::to_string ( ntohs ( addr.sin_port ) );
        redirect = "http://" + host + "/";
    }

    std::string wait_for_code ( std::string_view state )
    {
        const auto until = std::chrono::steady_clock::now () + std::chrono::minutes ( 3 );
        while ( std::chrono::steady_clock::now () < until )
        {
            pollfd    pfd{ sock.value, POLLIN, 0 };
            const int ready = ::poll ( &pfd, 1, 1000 );
            require ( ready >= 0 || errno == EINTR, "OAuth callback listener failed." );
            if ( ready <= 0 )
                continue;
            Fd peer ( ::accept4 ( sock.value, nullptr, nullptr, SOCK_CLOEXEC ) );
            if ( peer.value < 0 )
                continue;
            timeval tv{ 1, 0 };
            ::setsockopt ( peer.value, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof ( tv ) );
            ::setsockopt ( peer.value, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof ( tv ) );
            std::string            req_text;
            std::array<char, 1024> buf{};
            const auto peer_until = std::min ( until, std::chrono::steady_clock::now () + std::chrono::seconds ( 3 ) );
            while (
                req_text.size () < 8192 && req_text.find ( "\r\n\r\n" ) == std::string::npos
                && std::chrono::steady_clock::now () < peer_until
            )
            {
                const ssize_t n = ::recv ( peer.value, buf.data (), buf.size (), 0 );
                if ( n <= 0 )
                    break;
                req_text.append ( buf.data (), static_cast<std::size_t> ( n ) );
            }
            const auto reply =
                req_text.ends_with ( "\r\n\r\n" ) ? parse_callback ( req_text, state, host ) : std::nullopt;
            std::string message = reply ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 400 Bad Request\r\n";
            message +=
                "Content-Type: text/plain; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
            message += reply ? "Return to logi-option-open to finish." : "Invalid authorization callback.";
            static_cast<void> ( ::send ( peer.value, message.data (), message.size (), MSG_NOSIGNAL ) );
            if ( reply )
            {
                require ( !reply->denied, "Google authorization was declined." );
                return reply->code;
            }
        }
        throw std::runtime_error ( "Google authorization timed out." );
    }
};

void open_browser_linux ( const std::string& url )
{
    int pipes[ 2 ];
    if ( ::pipe2 ( pipes, O_CLOEXEC ) != 0 )
        throw std::runtime_error ( "Cannot open browser for Google authorization." );
    const pid_t pid = ::fork ();
    if ( pid < 0 )
    {
        ::close ( pipes[ 0 ] );
        ::close ( pipes[ 1 ] );
        throw std::runtime_error ( "Cannot fork browser process." );
    }
    if ( pid == 0 )
    {
        ::close ( pipes[ 0 ] );
        ::setsid ();
        const char* argv[] = { "xdg-open", url.c_str (), nullptr };
        ::execvp ( "xdg-open", const_cast<char* const*> ( argv ) );
        const int  err = errno;
        const auto w   = ::write ( pipes[ 1 ], &err, sizeof ( err ) );
        static_cast<void> ( w );
        _exit ( 127 );
    }
    ::close ( pipes[ 1 ] );
    int           err{};
    const ssize_t n = ::read ( pipes[ 0 ], &err, sizeof ( err ) );
    ::close ( pipes[ 0 ] );
    if ( n > 0 )
    {
        ::waitpid ( pid, nullptr, 0 );
        throw std::runtime_error ( "Cannot open the default browser (xdg-open) for Google authorization." );
    }
}
} // namespace

void authorize ( const Client& client )
{
    const auto        key = secret_key ( client );
    LoopbackListener  listener;
    const auto        verifier = random_code ();
    const auto        state    = random_code ();
    const std::string url =
        "https://accounts.google.com/o/oauth2/v2/auth?response_type=code&access_type=offline&prompt=consent"
        "&client_id="
        + url_encode ( client.id ) + "&scope=" + url_encode ( kScope )
        + "&redirect_uri=" + url_encode ( listener.redirect ) + "&state=" + url_encode ( state )
        + "&code_challenge_method=S256&code_challenge=" + challenge ( verifier );
    open_browser_linux ( url );
    const auto code = listener.wait_for_code ( state );
    const auto obj  = token_exchange (
        client,
        "grant_type=authorization_code&code=" + url_encode ( code ) + "&code_verifier=" + url_encode ( verifier )
            + "&redirect_uri=" + url_encode ( listener.redirect )
    );
    const auto about = response_obj (
        request ( "GET", "https://www.googleapis.com/drive/v3/about?fields=user(permissionId)", bearer ( obj ) )
    );
    const auto user = about.value ( QStringLiteral ( "user" ) ).toObject ();
    GrantLock  lock ( client );
    save_grant ( key, identifier ( user, "permissionId" ), json_str ( obj, "refresh_token" ) );
}

void disconnect ( const Client& client )
{
    const auto key = secret_key ( client );
    GrantLock  lock ( client );
    erase_secret ( key );
}

std::string account_id ( const Client& client )
{
    const auto grant = read_secret ( secret_key ( client ) );
    const auto end   = grant.find ( '\n' );
    return end == std::string::npos ? std::string{} : grant.substr ( 0, end );
}

Remote read ( const Client& client )
{
    const auto        access = access_header ( client );
    const auto        state  = current ( access.header );
    const std::string tag    = access.account + "/" + state.tag;
    if ( state.primary.head.id.empty () )
        return { {}, tag, false, false };
    auto reply = request ( "GET", std::string ( kApi ) + "/" + state.primary.head.id + "?alt=media", access.header );
    http_ok ( reply );
    require (
        reply.bytes.size () <= max_bytes && hash_b64 ( reply.bytes ) == state.primary.head.digest,
        "Drive snapshot failed its SHA-256 content check."
    );
    return { std::move ( reply.bytes ), tag, true, state.conflict };
}

void write ( const Client& client, const Remote& expected, std::span<const unsigned char> bytes )
{
    require ( !bytes.empty () && bytes.size () <= max_bytes, "Invalid Drive configuration size." );
    const auto  access = access_header ( client );
    const auto& auth   = access.header;
    require (
        expected.etag.starts_with ( access.account + "/" ),
        "Google Drive account changed. Read the configuration again."
    );
    auto state = current ( auth );
    if ( state.primary.id.empty () && !expected.exists )
    {
        create_anchor ( auth );
        state = current ( auth );
    }
    require ( !state.primary.id.empty (), "Drive has not indexed the new configuration yet. Retry." );
    require (
        expected.exists == !state.primary.head.id.empty () && expected.etag == access.account + "/" + state.tag,
        "Google Drive conflict. The cloud configuration changed."
    );
    const auto committed = state.primary.head.next;
    create_snapshot ( auth, state, bytes );
    const auto observed = current ( auth );
    require (
        observed.primary.head.id == committed && !observed.conflict,
        "Concurrent Google Drive changes were preserved. Resolve the conflict before synchronizing again."
    );
}

} // namespace drive

Options load_options ( const fs::path& mapping )
{
    const auto content = read_text_file ( options_path ( mapping ), 128 * 1024 );
    if ( !content )
        return {};
    std::istringstream         in ( *content );
    std::array<std::string, 7> lines;
    for ( auto& line : lines )
    {
        if ( !std::getline ( in, line ) )
            throw std::runtime_error ( "Incomplete sync settings" );
        if ( !line.empty () && line.back () == '\r' )
            line.pop_back ();
    }
    if ( in.peek () != EOF || lines[ 0 ] != "Logi Options Open sync 1" || ( lines[ 2 ] != "0" && lines[ 2 ] != "1" ) )
    {
        throw std::runtime_error ( "Invalid sync settings" );
    }
    Options options;
    if ( lines[ 1 ] == "webdav" )
        options.provider = Provider::webdav;
    else if ( lines[ 1 ] == "google_drive" )
        options.provider = Provider::google_drive;
    else if ( lines[ 1 ] != "onedrive" )
        throw std::runtime_error ( "Invalid saved sync provider" );
    options.automatic = ( lines[ 2 ] == "1" );
    options.url       = field_checked ( lines[ 3 ] );
    check_url ( options.url );
    options.user      = field_checked ( lines[ 4 ] );
    options.client_id = field_checked ( lines[ 5 ] );
    options.folder    = fs::path ( field_checked ( lines[ 6 ] ) );
    return options;
}

void save_options ( const fs::path& mapping, const Options& options )
{
    check_url ( options.url );
    std::string text = "Logi Options Open sync 1\n";
    text += provider_name ( options.provider );
    text += options.automatic ? "\n1\n" : "\n0\n";
    text += field_checked ( options.url ) + '\n' + field_checked ( options.user ) + '\n'
          + field_checked ( options.client_id ) + '\n' + field_checked ( options.folder.string () ) + '\n';
    if ( text.size () > 128 * 1024 )
        throw std::runtime_error ( "Sync options are too large" );
    write_atomic_file ( options_path ( mapping ), text, 0600 );
}

std::string credential_key ( const Options& options )
{
    if ( options.provider == Provider::onedrive )
    {
        throw std::runtime_error ( "OneDrive folder sync does not require a credential" );
    }
    const auto        key    = endpoint_id ( options );
    const std::string prefix = ( options.provider == Provider::google_drive ) ? "drive-client/" : "webdav/";
    return prefix + key;
}

SyncResult synchronize (
    const fs::path&                mapping,
    const Options&                 options,
    std::span<const unsigned char> local,
    Mode                           mode
)
{
    validate_package ( local );
    const auto safe = portable ( local );
    local           = safe;
    State state ( mapping, options );
    state.load ();
    switch ( options.provider )
    {
    case Provider::onedrive:
    {
        const auto folder = options.folder.empty () ? onedrive_folder () : options.folder;
        return reconcile (
            state,
            local,
            read_onedrive ( folder ),
            mode,
            [ & ] ( const Remote& old, auto bytes )
            {
                write_onedrive ( folder, bytes, old );
            }
        );
    }
    case Provider::webdav:
    {
        const WebDav endpoint{ options.url, options.user, read_secret ( credential_key ( options ) ) };
        return reconcile (
            state,
            local,
            read_webdav ( endpoint ),
            mode,
            [ & ] ( const Remote& old, auto bytes )
            {
                write_webdav ( endpoint, bytes, old.etag, !old.exists );
            }
        );
    }
    case Provider::google_drive:
    {
        const drive::Client client{ options.client_id, read_secret ( credential_key ( options ) ) };
        return reconcile (
            state,
            local,
            drive::read ( client ),
            mode,
            [ & ] ( const Remote& old, auto bytes )
            {
                drive::write ( client, old, bytes );
            }
        );
    }
    }
    throw std::runtime_error ( "Unknown sync provider" );
}

void acknowledge_download ( const fs::path& mapping, const Options& options, const SyncResult& result )
{
    acknowledge_download ( mapping, options, result, result.package );
}

void acknowledge_download (
    const fs::path&                mapping,
    const Options&                 options,
    const SyncResult&              result,
    std::span<const unsigned char> actual_local
)
{
    if ( result.status != Status::download )
        throw std::runtime_error ( "No sync download is pending" );
    State state ( mapping, options );
    state.load ();
    if ( state.id != result.target_id )
    {
        throw std::runtime_error ( "Sync target changed while applying the download" );
    }
    validate_package ( result.package );
    validate_package ( actual_local );
    const auto local  = digest_lower ( portable ( actual_local ) );
    const auto remote = digest_lower ( result.package );
    if ( state.prior != result.prior_baseline && ( state.local_digest != local || state.remote_digest != remote ) )
    {
        throw std::runtime_error ( "Sync baseline changed while applying the download" );
    }
    state.remember ( local, remote );
}

std::vector<unsigned char> build_local_snapshot (
    const std::filesystem::path&      mapping,
    const std::optional<std::string>& status_json
)
{
    const auto source = read_text_file ( mapping, 131072 );
    if ( !source || source->empty () )
        throw std::runtime_error ( "Active mappings file is missing" );
    auto config = loo_backup::decode ( *source );
    if ( status_json && !status_json->empty () )
    {
        QJsonParseError err{};
        const auto      doc = QJsonDocument::fromJson (
            QByteArray ( status_json->data (), static_cast<qsizetype> ( status_json->size () ) ),
            &err
        );
        if ( err.error == QJsonParseError::NoError && doc.isObject () )
        {
            const auto settings = doc.object ().value ( QStringLiteral ( "settings" ) ).toObject ();
            for ( unsigned i = 0; i < loo_backup::names.size (); ++i )
            {
                const auto key = QString::fromLatin1 (
                    loo_backup::names[ i ].data (),
                    static_cast<qsizetype> ( loo_backup::names[ i ].size () )
                );
                if ( settings.value ( key ).isDouble () )
                {
                    config.settings[ i ] = static_cast<unsigned> ( settings.value ( key ).toInt () );
                }
            }
        }
    }
    const auto encoded = loo_backup::encode ( config );
    return { encoded.begin (), encoded.end () };
}

std::filesystem::path save_cloud_recovery (
    const std::filesystem::path&   mapping,
    std::span<const unsigned char> before
)
{
    const auto abs = fs::absolute ( mapping );
    const auto dir = abs.parent_path () / "sync-backups";
    fs::create_directories ( dir );
    const auto now =
        std::chrono::duration_cast<std::chrono::microseconds> ( std::chrono::system_clock::now ().time_since_epoch () )
            .count ();
    const std::string stem = "before-cloud-" + std::to_string ( now ) + "-" + std::to_string ( ::getpid () );
    fs::path          path;
    Fd                fd;
    for ( unsigned long long suffix = 0;; ++suffix )
    {
        const auto name = suffix ? stem + "-" + std::to_string ( suffix ) : stem;
        path            = dir / ( name + ".ini" );
        fd              = Fd ( ::open ( path.c_str (), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600 ) );
        if ( fd.value >= 0 )
            break;
        if ( errno != EEXIST )
        {
            throw std::runtime_error ( "Cannot create local recovery backup" );
        }
    }
    std::size_t off = 0;
    while ( off < before.size () )
    {
        const ssize_t n = ::write ( fd.value, before.data () + off, before.size () - off );
        if ( n < 0 )
        {
            if ( errno == EINTR )
                continue;
            ::unlink ( path.c_str () );
            throw std::runtime_error ( "Failed to write local recovery backup" );
        }
        off += static_cast<std::size_t> ( n );
    }
    if ( ::fsync ( fd.value ) != 0 )
    {
        ::unlink ( path.c_str () );
        throw std::runtime_error ( "Failed to flush local recovery backup" );
    }
    return path;
}

void apply_downloaded_mappings (
    const std::filesystem::path&   mapping,
    std::span<const unsigned char> package_bytes,
    std::span<const unsigned char> local_before_bytes,
    bool                           keep_settings_in_ini
)
{
    const auto clean   = portable ( package_bytes );
    auto       decoded = loo_backup::decode ( { reinterpret_cast<const char*> ( clean.data () ), clean.size () } );
    const auto before  = loo_backup::decode (
        { reinterpret_cast<const char*> ( local_before_bytes.data () ), local_before_bytes.size () }
    );
    const auto retained = split_mapping ( before.mappings );
    decoded.mappings    = shared_text ( split_mapping ( decoded.mappings ), retained.private_keys ) + retained.retained;
    static_cast<void> ( parse ( decoded.mappings ) );

    const std::string to_write = keep_settings_in_ini ? loo_backup::encode ( decoded ) : decoded.mappings;
    if ( fs::is_symlink ( mapping ) )
    {
        throw std::runtime_error ( "Target mappings path cannot be a symbolic link" );
    }
    save_cloud_recovery ( mapping, local_before_bytes );
    write_atomic_file ( mapping, to_write, 0644 );
}

} // namespace loo_linux::config_sync
