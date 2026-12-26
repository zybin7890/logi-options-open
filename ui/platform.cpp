#include "platform.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace loo_ui::platform
{
QString configPath ()
{
    const auto override = qEnvironmentVariable ( "LOGI_OPTIONS_OPEN_CONFIG" );
    if ( !override.isEmpty () )
        return QFileInfo ( override ).absoluteFilePath ();
#ifdef Q_OS_WIN
    // Preserve existing portable Windows installations and their reload-event
    // path. Do not silently copy a live configuration to another directory.
    const auto portable = QCoreApplication::applicationDirPath () + QStringLiteral ( "/mappings.ini" );
    if ( QFileInfo::exists ( portable ) )
        return portable;
    auto base = qEnvironmentVariable ( "LOCALAPPDATA" );
    if ( base.isEmpty () )
        base = QStandardPaths::writableLocation ( QStandardPaths::GenericDataLocation );
#else
    const auto base = QStandardPaths::writableLocation ( QStandardPaths::GenericConfigLocation );
#endif
    return QDir ( base ).filePath ( QStringLiteral ( "logi-options-open/mappings.ini" ) );
}
QString cliPath ()
{
#ifdef Q_OS_WIN
    const auto name = QStringLiteral ( "logi-cli.exe" );
#else
    const auto name = QStringLiteral ( "logi-cli" );
#endif
    const auto sibling = QDir ( QCoreApplication::applicationDirPath () ).filePath ( name );
    return QFileInfo::exists ( sibling ) ? sibling : QStandardPaths::findExecutable ( name );
}
QStringList defaultConfigCandidates ()
{
#ifdef Q_OS_WIN
    const auto name = QStringLiteral ( "default-windows.ini" );
#else
    const auto name = QStringLiteral ( "default-linux.ini" );
#endif
    const auto directory = QCoreApplication::applicationDirPath ();
    return { directory + '/' + name, directory + QStringLiteral ( "/../share/logi-options-open/" ) + name };
}
QString fallbackConfig ()
{
    QString text = QStringLiteral (
        "# Third-party experimental mouse mappings.\n"
        "[global]\n0052 = MouseMiddle\n0053 = MouseBack\n0056 = MouseForward\n"
        "00C4 = WheelMode\n"
    );
#ifdef Q_OS_WIN
    text += QStringLiteral (
        "00C3 = Win+Tab\n00C3.left = Win+Ctrl+Left\n00C3.right = Win+Ctrl+Right\n00C3.up = Win\n00C3.down = Win+D\n"
    );
#else
    text += QStringLiteral (
        "00C3 = Super+Tab\n00C3.left = Ctrl+Alt+Left\n00C3.right = Ctrl+Alt+Right\n00C3.up = Super\n00C3.down = "
        "Super+D\n"
    );
#endif
    return text + QStringLiteral ( "thumb.left = VolumeDown\nthumb.right = VolumeUp\nthumb.speed = 100\n" );
}
QStringList startArguments ( const QString& config, bool takeOverOfficial )
{
#ifdef Q_OS_WIN
    return { takeOverOfficial ? QStringLiteral ( "run-preview" ) : QStringLiteral ( "run" ), config };
#else
    (void) takeOverOfficial;
    return { QStringLiteral ( "run" ), config };
#endif
}
QString actionShortcut ( const QString& portableChord )
{
    auto tokens = portableChord.split ( '+' );
    for ( auto& token : tokens )
    {
        token = token.trimmed ();
        if ( token != QStringLiteral ( "Meta" ) && token != QStringLiteral ( "Super" )
             && token != QStringLiteral ( "Win" ) )
            continue;
#ifdef Q_OS_WIN
        token = QStringLiteral ( "Win" );
#else
        token = QStringLiteral ( "Super" );
#endif
    }
    return tokens.join ( '+' );
}
QString profileName ( const QString& name )
{
    auto normalized = name.trimmed ().toLower ();
#ifdef Q_OS_WIN
    if ( !normalized.isEmpty () && normalized != QStringLiteral ( "global" ) && !normalized.contains ( '/' )
         && !normalized.contains ( '\\' ) && !normalized.contains ( '.' ) )
        normalized += QStringLiteral ( ".exe" );
#endif
    return normalized;
}
#ifdef Q_OS_WIN
namespace
{
bool isSkippedShellExe ( const QString& fileName )
{
    static const QSet<QString> skipped{
        QStringLiteral ( "textinputhost.exe" ),
        QStringLiteral ( "applicationframehost.exe" ),
        QStringLiteral ( "shellexperiencehost.exe" ),
        QStringLiteral ( "searchhost.exe" ),
        QStringLiteral ( "startmenuexperiencehost.exe" ),
        QStringLiteral ( "lockapp.exe" ),
        QStringLiteral ( "loo.exe" ),
        QStringLiteral ( "logi-native.exe" ),
        QStringLiteral ( "logi-cli.exe" ),
    };
    return skipped.contains ( fileName.toLower () );
}
struct RunningAppEnumContext
{
    QStringList   paths;
    QSet<QString> seen;
};
BOOL CALLBACK enumRunningAppsProc ( HWND hwnd, LPARAM lparam )
{
    if ( !IsWindowVisible ( hwnd ) || GetWindow ( hwnd, GW_OWNER ) != nullptr )
        return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId ( hwnd, &pid );
    if ( pid == 0 )
        return TRUE;
    HANDLE process = OpenProcess ( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid );
    if ( !process )
        return TRUE;
    wchar_t    buffer[ 1024 ];
    DWORD      size = static_cast<DWORD> ( sizeof ( buffer ) / sizeof ( buffer[ 0 ] ) );
    const bool ok   = QueryFullProcessImageNameW ( process, 0, buffer, &size ) != 0;
    CloseHandle ( process );
    if ( !ok || size == 0 )
        return TRUE;
    const QString   rawPath = QString::fromWCharArray ( buffer, static_cast<int> ( size ) );
    const QFileInfo info ( rawPath );
    if ( !info.exists () || info.suffix ().compare ( QStringLiteral ( "exe" ), Qt::CaseInsensitive ) != 0 )
        return TRUE;
    if ( isSkippedShellExe ( info.fileName () ) )
        return TRUE;
    const QString canonical = info.canonicalFilePath ().isEmpty () ? QDir::cleanPath ( rawPath ).toLower ()
                                                                   : info.canonicalFilePath ().toLower ();
    auto*         ctx       = reinterpret_cast<RunningAppEnumContext*> ( lparam );
    if ( !ctx->seen.contains ( canonical ) )
    {
        ctx->seen.insert ( canonical );
        ctx->paths.append ( QDir::cleanPath ( rawPath ) );
    }
    return TRUE;
}
} // namespace
#endif
QStringList runningApplicationPaths ()
{
#ifdef Q_OS_WIN
    RunningAppEnumContext ctx;
    EnumWindows ( &enumRunningAppsProc, reinterpret_cast<LPARAM> ( &ctx ) );
    return ctx.paths;
#else
    return {};
#endif
}
QString registeredAppPath ( const QString& exeName )
{
#ifdef Q_OS_WIN
    const QString clean = exeName.trimmed ();
    if ( clean.isEmpty () )
        return {};
    const QStringList roots{
        QStringLiteral ( "HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\" ) + clean,
        QStringLiteral ( "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\" ) + clean,
    };
    for ( const auto& root : roots )
    {
        const QSettings reg ( root, QSettings::NativeFormat );
        QString         candidate = reg.value ( QStringLiteral ( "." ) ).toString ().trimmed ();
        if ( candidate.startsWith ( '"' ) && candidate.endsWith ( '"' ) && candidate.size () > 1 )
            candidate = candidate.mid ( 1, candidate.size () - 2 ).trimmed ();
        if ( !candidate.isEmpty () && QFileInfo::exists ( candidate ) )
            return QDir::cleanPath ( candidate );
    }
#else
    (void) exeName;
#endif
    return {};
}
ExecutableMetadata executableMetadata ( const QString& path )
{
    ExecutableMetadata meta;
#ifdef Q_OS_WIN
    if ( path.isEmpty () || !QFileInfo::exists ( path ) )
        return meta;
    const std::wstring wpath  = QDir::toNativeSeparators ( path ).toStdWString ();
    DWORD              handle = 0;
    const DWORD        size   = GetFileVersionInfoSizeW ( wpath.c_str (), &handle );
    if ( size == 0 )
        return meta;
    QByteArray buffer ( static_cast<qsizetype> ( size ), '\0' );
    if ( !GetFileVersionInfoW ( wpath.c_str (), handle, size, buffer.data () ) )
        return meta;

    QStringList langs;
    auto        addLang = [ &langs ] ( const QString& tag )
    {
        const auto lower = tag.toLower ();
        if ( !langs.contains ( lower ) )
            langs.append ( lower );
    };
    struct LangCodePage
    {
        WORD language;
        WORD codePage;
    };
    LPVOID rawTrans = nullptr;
    UINT   transLen = 0;
    if ( VerQueryValueW ( buffer.constData (), L"\\VarFileInfo\\Translation", &rawTrans, &transLen ) && rawTrans
         && transLen >= sizeof ( LangCodePage ) )
    {
        const auto* pairs = static_cast<const LangCodePage*> ( rawTrans );
        const UINT  count = transLen / sizeof ( LangCodePage );
        for ( UINT i = 0; i < count; ++i )
            addLang ( QString::asprintf ( "%04x%04x", pairs[ i ].language, pairs[ i ].codePage ) );
    }
    addLang ( QStringLiteral ( "080404b0" ) );
    addLang ( QStringLiteral ( "040904b0" ) );
    addLang ( QStringLiteral ( "040904e4" ) );

    auto queryString = [ &buffer, &langs ] ( const QString& field ) -> QString
    {
        for ( const auto& lang : langs )
        {
            const std::wstring subBlock =
                ( QStringLiteral ( "\\StringFileInfo\\" ) + lang + QStringLiteral ( "\\" ) + field ).toStdWString ();
            LPVOID rawValue = nullptr;
            UINT   valueLen = 0;
            if ( VerQueryValueW ( buffer.constData (), subBlock.c_str (), &rawValue, &valueLen ) && rawValue
                 && valueLen > 0 )
            {
                const auto* text  = static_cast<const wchar_t*> ( rawValue );
                size_t      chars = 0;
                while ( chars < static_cast<size_t> ( valueLen ) && text[ chars ] != L'\0' )
                    ++chars;
                const QString value = QString::fromWCharArray ( text, static_cast<int> ( chars ) ).trimmed ();
                if ( !value.isEmpty () )
                    return value;
            }
        }
        return {};
    };
    meta.productName     = queryString ( QStringLiteral ( "ProductName" ) );
    meta.fileDescription = queryString ( QStringLiteral ( "FileDescription" ) );
    meta.comments        = queryString ( QStringLiteral ( "Comments" ) );
#else
    (void) path;
#endif
    return meta;
}
QString desktopNavigation ( bool right )
{
#ifdef Q_OS_WIN
    return right ? QStringLiteral ( "Win+Ctrl+Right" ) : QStringLiteral ( "Win+Ctrl+Left" );
#else
    return right ? QStringLiteral ( "Ctrl+Alt+Right" ) : QStringLiteral ( "Ctrl+Alt+Left" );
#endif
}
bool canSetThumbInvert ( bool backendRunning )
{
#ifdef Q_OS_WIN
    return !backendRunning; // Windows CLI explicitly rejects live thumb-invert.
#else
    (void) backendRunning;
    return true; // Linux serializes restore/set/reconfigure.
#endif
}
bool stopConfirmsRestoration ()
{
#ifdef Q_OS_WIN
    return false; // Named event only; query agent-status to observe actual exit.
#else
    return true; // IPC response follows successful hardware restoration.
#endif
}
void prepareProcess ( QProcess& process )
{
#ifdef Q_OS_WIN
    process.setCreateProcessArgumentsModifier (
        [] ( QProcess::CreateProcessArguments* arguments )
        {
            arguments->flags |= 0x08000000; // CREATE_NO_WINDOW; CLI has no interactive UI.
        }
    );
#else
    (void) process;
#endif
}
ReloadResult reloadResult ( bool success, const QJsonObject& reply )
{
    if ( !success )
        return ReloadResult::Rejected;
    if ( reply.value ( QStringLiteral ( "reloaded" ) ).toBool () )
        return ReloadResult::Applied;
#ifdef Q_OS_WIN
    if ( reply.value ( QStringLiteral ( "reload_requested" ) ).toBool () )
        return ReloadResult::Notified;
#endif
    return ReloadResult::Rejected;
}
PlaybackResult playbackResult ( bool success, const QJsonObject& reply )
{
    if ( !success )
        return PlaybackResult::Failed;
    if ( reply.value ( QStringLiteral ( "accepted" ) ).toBool () )
        return reply.value ( QStringLiteral ( "completed" ) ).toBool () ? PlaybackResult::Completed
                                                                        : PlaybackResult::Queued;
#ifdef Q_OS_WIN
    // Existing Windows playback runs synchronously, but execute() only logs
    // rejected SendInput calls. Exit 0 does not prove target input delivery.
    if ( reply.isEmpty () )
        return PlaybackResult::Attempted;
#endif
    return PlaybackResult::Failed;
}
} // namespace loo_ui::platform
