#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace loo_linux::config_sync
{

inline constexpr std::size_t max_bytes = 4 * 1024 * 1024;

enum class Provider
{
    onedrive,
    webdav,
    google_drive
};

struct Options
{
    Provider              provider{ Provider::onedrive };
    std::string           url;
    std::string           user;
    std::string           client_id;
    std::filesystem::path folder;
    bool                  automatic{ false };
};

struct Remote
{
    std::vector<unsigned char> bytes;
    std::string                etag;
    bool                       exists{ false };
    bool                       conflict{ false };
};

struct HttpReply
{
    unsigned                   status{ 0 };
    std::string                etag;
    std::vector<unsigned char> bytes;
};

enum class Mode
{
    sync,
    prefer_local,
    prefer_remote
};
enum class Status
{
    unchanged,
    uploaded,
    download,
    conflict
};

struct SyncResult
{
    Status                     status{ Status::unchanged };
    std::vector<unsigned char> package;
    std::string                prior_baseline;
    std::string                target_id;
};

struct WebDav
{
    std::string url;
    std::string user;
    std::string password;
};

// Transport & secret storage
HttpReply request (
    std::string_view               method,
    std::string_view               url,
    std::string_view               headers  = {},
    std::span<const unsigned char> body     = {},
    std::string_view               user     = {},
    std::string_view               password = {}
);

std::filesystem::path secrets_file_path ();
std::string           read_secret ( std::string_view key );
void                  write_secret ( std::string_view key, std::string_view value );
void                  erase_secret ( std::string_view key );

// WebDAV provider
Remote read_webdav ( const WebDav& endpoint );
void   write_webdav (
    const WebDav&                  endpoint,
    std::span<const unsigned char> bytes,
    const std::string&             expected_etag,
    bool                           create
);

// Local OneDrive / Google Drive synced folder provider
std::filesystem::path onedrive_folder ();
Remote                read_onedrive ( const std::filesystem::path& root );
void write_onedrive ( const std::filesystem::path& root, std::span<const unsigned char> bytes, const Remote& expected );

// Google Drive OAuth + appDataFolder provider
namespace drive
{
struct Client
{
    std::string id;
    std::string secret;
};
void        authorize ( const Client& client );
void        disconnect ( const Client& client );
std::string account_id ( const Client& client );
Remote      read ( const Client& client );
void        write ( const Client& client, const Remote& expected, std::span<const unsigned char> bytes );
} // namespace drive

// Sync options & 3-way baseline engine
std::string_view provider_name ( Provider provider );
Provider         parse_provider ( std::string_view name );
Mode             parse_mode ( std::string_view name );
std::string_view status_name ( Status status );

Options     load_options ( const std::filesystem::path& mapping );
void        save_options ( const std::filesystem::path& mapping, const Options& options );
std::string credential_key ( const Options& options );

SyncResult synchronize (
    const std::filesystem::path&   mapping,
    const Options&                 options,
    std::span<const unsigned char> local,
    Mode                           mode = Mode::sync
);

void acknowledge_download ( const std::filesystem::path& mapping, const Options& options, const SyncResult& result );

void acknowledge_download (
    const std::filesystem::path&   mapping,
    const Options&                 options,
    const SyncResult&              result,
    std::span<const unsigned char> actual_local
);

// Snapshot & safe recovery helpers
std::vector<unsigned char> build_local_snapshot (
    const std::filesystem::path&      mapping,
    const std::optional<std::string>& status_json = std::nullopt
);
std::filesystem::path save_cloud_recovery (
    const std::filesystem::path&   mapping,
    std::span<const unsigned char> before
);

// Applies a downloaded settings.logi package to mappings.ini (saving a recovery backup first).
// If keep_settings_in_ini is true, device settings are preserved in the backup header of mappings.ini
// (so offline sync retains them); otherwise only decoded.mappings is written (when live-applied).
void apply_downloaded_mappings (
    const std::filesystem::path&   mapping,
    std::span<const unsigned char> package_bytes,
    std::span<const unsigned char> local_before_bytes,
    bool                           keep_settings_in_ini = true
);

} // namespace loo_linux::config_sync
