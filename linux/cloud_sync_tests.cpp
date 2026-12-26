#include "../configuration_backup.hpp"
#include "config_sync_linux.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using namespace loo_linux::config_sync;

namespace
{

void check ( bool ok, const char* msg )
{
    if ( !ok )
        throw std::runtime_error ( msg );
}

template <class Fn>
void rejected ( Fn&& call )
{
    try
    {
        call ();
    }
    catch ( const std::exception& )
    {
        return;
    }
    throw std::runtime_error ( "Expected operation to be rejected" );
}

template <class Fn>
void expect_failure_with ( Fn&& call, std::string_view reason = {} )
{
    try
    {
        call ();
    }
    catch ( const std::exception& e )
    {
        const std::string_view text = e.what ();
        check (
            text.find ( "sample-user" ) == std::string_view::npos
                && text.find ( "sample-password" ) == std::string_view::npos,
            "WebDAV error exposed credentials"
        );
        if ( !reason.empty () )
        {
            check ( text.find ( reason ) != std::string_view::npos, "Unexpected WebDAV error text" );
        }
        return;
    }
    throw std::runtime_error ( "WebDAV operation unexpectedly succeeded" );
}

using Bytes = std::vector<unsigned char>;

Bytes make_package ( char key, unsigned dpi = 5000 )
{
    loo_backup::Configuration cfg;
    cfg.mappings       = "[global]\n0053=" + std::string ( 1, key ) + "\n";
    cfg.settings[ 0 ]  = dpi;
    const auto encoded = loo_backup::encode ( cfg );
    return { encoded.begin (), encoded.end () };
}

Bytes mapping_only_bytes ( char key )
{
    const std::string m = "[global]\n0053=" + std::string ( 1, key ) + "\n";
    return { m.begin (), m.end () };
}

struct TempDir
{
    fs::path root;
    explicit TempDir ( std::string_view name )
    {
        root = fs::temp_directory_path () / ( std::string ( name ) + "-" + std::to_string ( ::getpid () ) );
        std::error_code ec;
        fs::remove_all ( root, ec );
        check ( fs::create_directories ( root, ec ), "Cannot create temporary directory" );
    }
    ~TempDir ()
    {
        std::error_code ec;
        fs::remove_all ( root, ec );
    }
};

int run_engine_tests ()
{
    TempDir    fixture ( "logi-cloud-engine" );
    const auto secrets = fixture.root / ".sync-secrets";
    ::setenv ( "LOGI_SYNC_SECRETS_PATH", secrets.c_str (), 1 );

    const auto client_a = fixture.root / "first.ini";
    const auto client_b = fixture.root / "second.ini";
    const auto one      = make_package ( 'A' );
    const auto two      = make_package ( 'B' );
    const auto three    = make_package ( 'C' );
    const auto four     = make_package ( 'D' );

    Options opts;
    opts.provider = Provider::onedrive;
    opts.folder   = fixture.root / "DriveFolder";
    fs::create_directories ( opts.folder );
    opts.url       = "https://example.invalid/dav/settings.logi";
    opts.user      = "alice";
    opts.client_id = "client-123.apps.googleusercontent.com";
    opts.automatic = true;

    check ( !load_options ( client_a ).automatic, "Fresh profile should have automatic=false" );
    save_options ( client_a, opts );
    const auto saved = load_options ( client_a );
    check (
        saved.automatic && saved.folder == opts.folder && saved.user == opts.user && saved.url == opts.url
            && saved.client_id == opts.client_id,
        "Sync options round-trip mismatch"
    );

    auto invalid = opts;
    invalid.url  = "https://user:pass@example.invalid/dav/settings.logi";
    rejected (
        [ & ]
        {
            save_options ( client_a, invalid );
        }
    );
    check ( load_options ( client_a ).url == saved.url, "Rejected save damaged options" );

    // Secrets storage: 0600 permissions and per-(url, user) isolation
    Options web     = opts;
    web.provider    = Provider::webdav;
    const auto key1 = credential_key ( web );
    auto       web2 = web;
    web2.user       = "bob";
    check (
        key1 != credential_key ( web2 ) && key1.find ( web.user ) == std::string::npos,
        "WebDAV credential key did not isolate users"
    );
    write_secret ( key1, "secret-alpha" );
    struct stat st{};
    check ( ::stat ( secrets.c_str (), &st ) == 0 && ( st.st_mode & 0777 ) == 0600, "Secrets file mode must be 0600" );
    check ( read_secret ( key1 ) == "secret-alpha", "Secret round-trip failed" );
    erase_secret ( key1 );
    check ( read_secret ( key1 ).empty (), "Secret was not erased" );

    // Local OneDrive / synced folder 2-client 3-way conflict & baseline checks
    const auto sync = [ & ] ( const fs::path& profile, const Bytes& data, Mode mode = Mode::sync )
    {
        return synchronize ( profile, opts, data, mode );
    };
    check ( sync ( client_a, one ).status == Status::uploaded, "First upload failed" );
    check ( sync ( client_a, one ).status == Status::unchanged, "Idempotent sync rewrote remote" );
    check ( sync ( client_b, two ).status == Status::conflict, "New client overwrote existing remote" );

    const auto pending = sync ( client_b, two, Mode::prefer_remote );
    check ( pending.status == Status::download && pending.package == one, "Wrong downloaded package" );
    check ( sync ( client_b, two ).status == Status::conflict, "Unapplied download advanced baseline" );
    rejected (
        [ & ]
        {
            acknowledge_download ( client_a, opts, pending );
        }
    );
    acknowledge_download ( client_b, opts, pending );

    // Legacy 64-char baseline file compatibility
    const auto  legacy_state = fixture.root / ( ".logi-sync-" + pending.target_id + ".state" );
    std::string legacy_hash;
    {
        std::ifstream st_in ( legacy_state );
        std::getline ( st_in, legacy_hash );
    }
    check ( legacy_hash.size () == 64, "Unexpected saved baseline hash size" );
    {
        std::ofstream st_out ( legacy_state, std::ios::binary | std::ios::trunc );
        st_out << legacy_hash;
    }
    check ( sync ( client_b, one ).status == Status::unchanged, "Legacy baseline was not accepted" );
    check ( sync ( client_b, two ).status == Status::uploaded, "Local-only edit failed to upload" );

    const auto remote_only = sync ( client_a, one );
    check ( remote_only.status == Status::download && remote_only.package == two, "Remote edit not downloaded" );
    check (
        sync ( client_a, three ).status == Status::conflict && read_onedrive ( opts.folder ).bytes == two,
        "Two-sided edit did not preserve remote"
    );
    check ( sync ( client_a, three, Mode::prefer_local ).status == Status::uploaded, "prefer_local failed" );
    rejected (
        [ & ]
        {
            acknowledge_download ( client_a, opts, remote_only );
        }
    );
    check ( sync ( client_a, three ).status == Status::unchanged, "Stale ack damaged baseline" );

    // Deleted remote file triggers conflict instead of silent recreation
    fs::remove ( opts.folder / "Logi Options Open" / "settings.logi" );
    check (
        sync ( client_a, three ).status == Status::conflict && !read_onedrive ( opts.folder ).exists,
        "Unexpectedly recreated deleted remote file"
    );
    check ( sync ( client_a, three, Mode::prefer_local ).status == Status::uploaded, "Explicit re-upload failed" );

    // Normalized apply acknowledgement (different local DPI retained vs downloaded mapping-only package)
    auto other   = opts;
    other.folder = fixture.root / "OtherDrive";
    fs::create_directories ( other.folder );
    const auto without_dpi  = mapping_only_bytes ( 'E' );
    const auto retained_dpi = make_package ( 'E' );
    write_onedrive ( other.folder, without_dpi, {} );
    const auto partial = synchronize ( client_a, other, three, Mode::prefer_remote );
    check ( partial.status == Status::download, "Expected download for partial package" );
    acknowledge_download ( client_a, other, partial, retained_dpi );
    check (
        synchronize ( client_a, other, retained_dpi ).status == Status::unchanged
            && read_onedrive ( other.folder ).bytes == without_dpi,
        "Retained DPI triggered spurious upload"
    );

    // Recovery backup + apply_downloaded_mappings
    const auto apply_target = fixture.root / "applied.ini";
    {
        std::ofstream f ( apply_target, std::ios::binary );
        f.write ( reinterpret_cast<const char*> ( one.data () ), one.size () );
    }
    apply_downloaded_mappings ( apply_target, two, one, true );
    const auto applied_snapshot = build_local_snapshot ( apply_target );
    check ( applied_snapshot == two, "apply_downloaded_mappings did not persist package" );
    check ( fs::exists ( fixture.root / "sync-backups" ), "Recovery backup directory missing" );

    check ( !Options{}.automatic, "Folder sync must be opt-in" );
    const auto root             = fixture.root / "sync-backups";
    const auto recovery         = fs::directory_iterator ( root )->path ();
    const auto rollbackSnapshot = build_local_snapshot ( recovery );
    check ( rollbackSnapshot == one, "Pre-download recovery contents changed" );
    apply_downloaded_mappings ( apply_target, rollbackSnapshot, applied_snapshot, true );
    check ( build_local_snapshot ( apply_target ) == one, "Recovery failed to restore DPI and bindings" );
    const auto broken = fixture.root / "BrokenDrive";
    fs::create_directories ( broken / "Logi Options Open" );
    const auto target = broken / "Logi Options Open" / "settings.logi";
    std::ofstream ( target, std::ios::binary ) << "# Logi Options Open backup v1\n# setting.dpi=3100\n";
    Options corrupted;
    corrupted.folder = broken;
    rejected (
        [ & ]
        {
            synchronize ( apply_target, corrupted, one, Mode::prefer_remote );
        }
    );
    check ( build_local_snapshot ( apply_target ) == one, "Corrupt package replaced local mappings" );
    fs::remove ( target );
    write_onedrive ( broken, two, {} );
    check (
        synchronize ( apply_target, corrupted, one, Mode::prefer_remote ).status == Status::download,
        "A valid replacement must work after a corrupt package"
    );
    std::cout << "PASS: opt-in default, truncated folder package rejected, valid retry, pre-download rollback.\n";

    // Simulated mounted drive only. No real user file or provider is accessed.
    Options isolated;
    isolated.folder         = fixture.root / "fake-mount";
    const auto        local = fixture.root / "portable.ini";
    const std::string mixed = "# UI smart.private {name:personal}\n[global]\n0053=A\n0052=TextHex(0041)\n"
                              "0056=Open(/private/folder)\n00c4=Text(secret)\n[/private/app]\n0053=B\n";
    std::ofstream ( local ) << mixed;
    const auto before = build_local_snapshot ( local );
    rejected (
        [ & ]
        {
            synchronize ( local, isolated, before );
        }
    );
    check ( !fs::exists ( isolated.folder ), "Missing mount was silently created" );
    fs::create_directory ( isolated.folder );
    check ( synchronize ( local, isolated, before ).status == Status::uploaded, "Portable upload failed" );
    const auto        mounted = read_onedrive ( isolated.folder );
    const std::string safe ( mounted.bytes.begin (), mounted.bytes.end () );
    check ( loo_backup::decode ( safe ).mappings == "[global]\n0053=A\n", "Private data leaked into portable package" );
    check ( synchronize ( local, isolated, before ).status == Status::unchanged, "Portable baseline changed" );
    write_onedrive ( isolated.folder, two, mounted );
    const auto update = synchronize ( local, isolated, before );
    check ( update.status == Status::download, "Expected portable update" );
    apply_downloaded_mappings ( local, update.package, before );
    const auto actual   = build_local_snapshot ( local );
    const auto restored = loo_backup::decode ( std::string ( actual.begin (), actual.end () ) ).mappings;
    for (
        const auto* item :
        { "0053=B", "TextHex(0041)", "Text(secret)", "Open(/private/folder)", "[/private/app]", "# UI smart.private" }
    )
        check ( restored.find ( item ) != std::string::npos, "Lost local-only setting on download" );
    acknowledge_download ( local, isolated, update, actual );
    check (
        synchronize ( local, isolated, actual ).status == Status::unchanged,
        "Merged private data changed baseline"
    );

    // Symlink in synced folder is rejected
    const auto sym_root = fixture.root / "SymDrive";
    fs::create_directories ( sym_root / "Logi Options Open" );
    fs::create_symlink ( apply_target, sym_root / "Logi Options Open" / "settings.logi" );
    rejected (
        [ & ]
        {
            read_onedrive ( sym_root );
        }
    );

    std::cout << "PASS: Linux cloud config sync engine, OneDrive/folder sync, 3-way conflict, and recovery checks.\n";
    return 0;
}

int run_webdav_tests ( const std::string& port )
{
    TempDir    fixture ( "logi-webdav-loopback" );
    const auto secrets = fixture.root / ".sync-secrets";
    ::setenv ( "LOGI_SYNC_SECRETS_PATH", secrets.c_str (), 1 );

    const std::string origin = "http://127.0.0.1:" + port;
    const auto        target = [ & ] ( std::string_view path )
    {
        return WebDav{ origin + std::string ( path ), "sample-user", "sample-password" };
    };

    // 1. Protocol & security boundary checks (mirrors windows-native/tests/config_sync_webdav.cpp)
    const auto  file = target ( "/dav/My%20Mouse.bin?version=1" );
    const Bytes one{ 0, 0xff, 42, 10 }, two{ 1, 97, 0, 2, 3 };
    check ( !read_webdav ( file ).exists, "Missing file should be absent" );
    write_webdav ( file, one, {}, true );
    const auto first = read_webdav ( file );
    check ( first.exists && first.bytes == one && first.etag == "\"v1\"", "Incorrect read after create" );
    expect_failure_with (
        [ & ]
        {
            write_webdav ( file, two, {}, true );
        },
        "412"
    );
    write_webdav ( file, two, first.etag, false );
    expect_failure_with (
        [ & ]
        {
            write_webdav ( file, one, first.etag, false );
        },
        "412"
    );
    const auto second = read_webdav ( file );
    check ( second.exists && second.bytes == two && second.etag == "\"v2\"", "Stale ETag overwrote remote" );

    for ( const auto* path : { "/weak", "/missing-etag", "/multiple-tags" } )
    {
        const auto remote = read_webdav ( target ( path ) );
        check ( remote.exists && remote.etag.empty () && !remote.bytes.empty (), "Unsafe validator kept" );
        expect_failure_with (
            [ & ]
            {
                write_webdav ( target ( path ), one, remote.etag, false );
            },
            "strong"
        );
    }
    for ( const auto* tag : { "*", "W/\"v1\"", "\"v1\", \"v2\"", "\"a\r\nInjected: value\"" } )
    {
        expect_failure_with (
            [ & ]
            {
                write_webdav ( file, one, tag, false );
            },
            "strong"
        );
    }
    auto unauthorized     = file;
    unauthorized.password = "invalid";
    expect_failure_with (
        [ & ]
        {
            read_webdav ( unauthorized );
        },
        "401"
    );
    expect_failure_with (
        [ & ]
        {
            read_webdav ( target ( "/redirect" ) );
        },
        "307"
    );
    expect_failure_with (
        [ & ]
        {
            write_webdav ( target ( "/redirect" ), one, {}, true );
        },
        "307"
    );
    expect_failure_with (
        [ & ]
        {
            read_webdav ( target ( "/large-stream" ) );
        }
    );
    expect_failure_with (
        [ & ]
        {
            write_webdav ( file, Bytes ( max_bytes + 1 ), {}, true );
        },
        "size"
    );
    expect_failure_with (
        [ & ]
        {
            read_webdav ( WebDav{ "http://example.invalid/config", "sample-user", "sample-password" } );
        }
    );

    // 2. Full 3-way conflict detection over WebDAV across two clients
    const auto client_a = fixture.root / "dav_a.ini";
    const auto client_b = fixture.root / "dav_b.ini";
    Options    dav_opts;
    dav_opts.provider = Provider::webdav;
    dav_opts.url      = origin + "/dav/settings.logi";
    dav_opts.user     = "sample-user";
    write_secret ( credential_key ( dav_opts ), "sample-password" );

    const auto pkg_a = make_package ( 'X', 1600 );
    const auto pkg_b = make_package ( 'Y', 3200 );
    const auto pkg_c = make_package ( 'Z', 4000 );

    check (
        synchronize ( client_a, dav_opts, pkg_a ).status == Status::uploaded,
        "WebDAV client_a initial upload failed"
    );
    check ( synchronize ( client_a, dav_opts, pkg_a ).status == Status::unchanged, "WebDAV idempotent sync failed" );
    check (
        synchronize ( client_b, dav_opts, pkg_b ).status == Status::conflict,
        "WebDAV new client did not detect conflict"
    );
    const auto dl = synchronize ( client_b, dav_opts, pkg_b, Mode::prefer_remote );
    check ( dl.status == Status::download && dl.package == pkg_a, "WebDAV prefer_remote download failed" );
    acknowledge_download ( client_b, dav_opts, dl );
    check (
        synchronize ( client_b, dav_opts, pkg_b ).status == Status::uploaded,
        "WebDAV client_b update upload failed"
    );
    // Now both remote (pkg_b) and client_a (pkg_c vs baseline pkg_a) changed -> conflict!
    check (
        synchronize ( client_a, dav_opts, pkg_c ).status == Status::conflict,
        "WebDAV two-sided edit did not return conflict"
    );
    check (
        synchronize ( client_a, dav_opts, pkg_c, Mode::prefer_local ).status == Status::uploaded,
        "WebDAV prefer_local resolution failed"
    );

    std::cout << "PASS: Linux 127.0.0.1 WebDAV loopback (ETag, 401/307/412, size cap, and 3-way conflict).\n";
    return 0;
}

} // namespace

int main ( int argc, char** argv )
{
    try
    {
        if ( argc == 1 )
            return run_engine_tests ();
        if ( argc == 3 && std::string_view ( argv[ 1 ] ) == "--webdav" )
            return run_webdav_tests ( argv[ 2 ] );
        throw std::runtime_error ( "Usage: logi-linux-cloud-sync-tests [--webdav PORT]" );
    }
    catch ( const std::exception& e )
    {
        std::cerr << e.what () << '\n';
        return 1;
    }
}
