#include "../configuration_backup.hpp"
#include "../first_run.hpp"
#include "../flow/flow_lan.hpp"
#include "../options_plus_import_core.hpp"
#ifdef __linux__
#include "../linux/import_windows.hpp"

#include <QStandardPaths>
#endif
#include "../windows-native/native_dpi.hpp"
#include "../windows-native/native_smartshift.hpp"
#include "action_list.hpp"
#include "assets.hpp"
#include "device_canvas.hpp"
#include "platform.hpp"
#include "ring_ui.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsEffect>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMainWindow>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QSysInfo>
#include <QTabBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QUrl>
#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <QButtonGroup>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QSizeGrip>
#include <QTime>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWindow>
#ifdef Q_OS_LINUX
#include "../linux/autostart_linux.hpp"
#include "linux_panel.hpp"
#endif
#include <QCloseEvent>
#include <QSystemTrayIcon>
#ifdef LOGI_GUI_TEST
#include <QDebug>
#include <QScreen>
#include <QtTest/QTest>
#include <QWindow>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace
{

constexpr auto title = "logi-option-open";
QIcon          glyph ( const QString& name, const QColor& color = QColor ( "#eeeeee" ) )
{
    QPixmap image ( 64, 64 );
    image.fill ( Qt::transparent );
    image.setDevicePixelRatio ( 2 );
    QPainter p ( &image );
    p.setRenderHint ( QPainter::Antialiasing );
    p.setPen ( QPen ( color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
    p.setBrush ( Qt::NoBrush );
    if ( name == "back" )
    {
        p.drawLine ( 23, 16, 9, 16 );
        p.drawLine ( 9, 16, 15, 10 );
        p.drawLine ( 9, 16, 15, 22 );
    }
    else if ( name == "close" )
    {
        p.drawLine ( 10, 10, 22, 22 );
        p.drawLine ( 22, 10, 10, 22 );
    }
    else if ( name == "minimize" )
        p.drawLine ( 9, 17, 23, 17 );
    else if ( name == "add" )
    {
        p.drawLine ( 16, 6, 16, 26 );
        p.drawLine ( 6, 16, 26, 16 );
    }
    else if ( name == "global" )
    {
        for ( int x : { 11, 21 } )
            for ( int y : { 11, 21 } )
                p.drawEllipse ( QPointF ( x, y ), 3.2, 3.2 );
    }
    else if ( name == "smart" )
    {
        // Official Smart Actions circular arrow + checkmark + teal dot badge (ref-official20.png)
        p.drawArc ( QRectF ( 6, 8, 19, 19 ), 45 * 16, 265 * 16 );
        p.drawPolyline ( QPolygonF{ { 22, 7 }, { 25, 12 }, { 19, 13 } } );
        p.drawPolyline ( QPolygonF{ { 12, 17.5 }, { 15, 20.5 }, { 20.5, 14.5 } } );
        p.setPen ( Qt::NoPen );
        p.setBrush ( QColor ( "#00ead0" ) );
        p.drawEllipse ( QPointF ( 26.5, 6.5 ), 3.2, 3.2 );
    }
    else if ( name == "ring" )
    {
        // Official Actions Ring 7-dot ring + teal dot badge (ref-official20.png)
        constexpr double r = 9.5;
        for ( int i = 0; i < 7; ++i )
        {
            const double a = ( -90 + i * 45 ) * 3.141592653589793 / 180.0;
            p.setPen ( Qt::NoPen );
            p.setBrush ( color );
            p.drawEllipse (
                QPointF ( 15.5 + r * std::cos ( a ), 16.5 + r * std::sin ( a ) ),
                i == 0 ? 2.1 : 1.6,
                i == 0 ? 2.1 : 1.6
            );
        }
        p.setBrush ( QColor ( "#00ead0" ) );
        p.drawEllipse ( QPointF ( 26.5, 6.5 ), 3.2, 3.2 );
    }
    else if ( name == "refresh" )
    {
        p.drawArc ( QRectF ( 6, 6, 20, 20 ), 35 * 16, 285 * 16 );
        p.drawLine ( 25, 5, 25, 12 );
        p.drawLine ( 25, 12, 18, 12 );
    }
    else if ( name == "buttons" )
    {
        p.setPen ( QPen ( color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
        p.drawRoundedRect ( QRectF ( 5, 8.5, 13, 4.5 ), 2.25, 2.25 );
        p.drawEllipse ( QPointF ( 23, 10.75 ), 2.25, 2.25 );
        p.drawRoundedRect ( QRectF ( 5, 17.5, 20, 3.5 ), 1.75, 1.75 );
    }
    else if ( name == "pointer" )
    {
        p.drawRoundedRect ( QRectF ( 8.5, 3.5, 15, 25 ), 7.5, 7.5 );
        p.drawLine ( QPointF ( 16, 8.5 ), QPointF ( 16, 13.5 ) );
    }
    else if ( name == "easy" )
    {
        p.drawRoundedRect ( QRectF ( 4.5, 6.5, 18, 13 ), 2.2, 2.2 );
        p.drawLine ( QPointF ( 13.5, 19.5 ), QPointF ( 13.5, 23.5 ) );
        p.drawLine ( QPointF ( 8.5, 23.5 ), QPointF ( 18.5, 23.5 ) );
        p.drawRoundedRect ( QRectF ( 23.5, 13.5, 5, 10 ), 1.4, 1.4 );
        p.drawEllipse ( QPointF ( 26, 17 ), 0.8, 0.8 );
    }
    else if ( name == "flow" )
    {
        p.drawRoundedRect ( QRectF ( 3.5, 7, 14, 12.5 ), 2, 2 );
        p.drawRoundedRect ( QRectF ( 14.5, 12.5, 14, 12.5 ), 2, 2 );
        p.drawLine ( QPointF ( 7, 23.5 ), QPointF ( 13, 23.5 ) );
    }
    else if ( name == "settings" )
    {
        // Official rounded gear (used on Home top-right)
        QPainterPath  gear;
        constexpr int teeth = 8;
        const double  cx = 16, cy = 16;
        for ( int i = 0; i < teeth * 2; ++i )
        {
            const double  a  = i * 3.141592653589793 / teeth;
            const double  rr = ( i % 2 == 0 ) ? 11.5 : 8.2;
            const QPointF pt ( cx + rr * std::cos ( a ), cy + rr * std::sin ( a ) );
            if ( i == 0 )
                gear.moveTo ( pt );
            else
                gear.lineTo ( pt );
        }
        gear.closeSubpath ();
        p.setPen ( QPen ( color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
        p.drawPath ( gear );
        p.drawEllipse ( QPointF ( 16, 16 ), 3.6, 3.6 );
    }
    else if ( name == "settings-bars" )
    {
        // Official Device sidebar Settings icon: staggered 3 bars (long, short, long)
        p.setPen ( QPen ( color, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
        p.drawLine ( QPointF ( 7, 10 ), QPointF ( 22, 10 ) );
        p.drawLine ( QPointF ( 7, 16 ), QPointF ( 16.5, 16 ) );
        p.drawLine ( QPointF ( 7, 22 ), QPointF ( 22, 22 ) );
    }
    else if ( name == "copy" )
    {
        p.drawRoundedRect ( QRectF ( 11, 10, 13, 15 ), 2, 2 );
        p.drawPolyline ( QPolygonF{ { 8, 20 }, { 6.5, 20 }, { 6.5, 6.5 }, { 20, 6.5 }, { 20, 8 } } );
    }
    else if ( name == "tpl-browser" )
    {
        p.drawRoundedRect ( QRectF ( 5, 7, 22, 18 ), 3, 3 );
        p.drawLine ( 5, 12, 27, 12 );
        p.drawEllipse ( QPointF ( 9, 9.5 ), 0.8, 0.8 );
        p.drawEllipse ( QPointF ( 12.5, 9.5 ), 0.8, 0.8 );
    }
    else if ( name == "tpl-doc" )
    {
        p.drawRoundedRect ( QRectF ( 7, 4.5, 18, 23 ), 2.5, 2.5 );
        p.drawLine ( 11, 11, 21, 11 );
        p.drawLine ( 11, 16, 21, 16 );
        p.drawLine ( 11, 21, 17, 21 );
    }
    else if ( name == "tpl-copy" )
    {
        p.drawRoundedRect ( QRectF ( 11, 10, 14, 16 ), 2, 2 );
        p.drawPolyline ( QPolygonF{ { 8.5, 21 }, { 6.5, 21 }, { 6.5, 6 }, { 20.5, 6 }, { 20.5, 8 } } );
    }
    else if ( name == "tpl-save" )
    {
        p.drawRoundedRect ( QRectF ( 6, 6, 20, 20 ), 2.5, 2.5 );
        p.drawRect ( QRectF ( 10, 6, 12, 7 ) );
        p.drawRect ( QRectF ( 10, 18, 12, 8 ) );
    }
    else if ( name == "tpl-code" )
    {
        p.drawPolyline ( QPolygonF{ { 11, 11 }, { 6, 16 }, { 11, 21 } } );
        p.drawPolyline ( QPolygonF{ { 21, 11 }, { 26, 16 }, { 21, 21 } } );
        p.drawLine ( 18, 9, 14, 23 );
    }
    else if ( name == "tpl-search" )
    {
        p.drawEllipse ( QPointF ( 14.5, 14.5 ), 7, 7 );
        p.drawLine ( QPointF ( 19.5, 19.5 ), QPointF ( 25.5, 25.5 ) );
    }
    else if ( name == "tpl-zoom" )
    {
        p.drawEllipse ( QPointF ( 14.5, 14.5 ), 7, 7 );
        p.drawLine ( QPointF ( 19.5, 19.5 ), QPointF ( 25.5, 25.5 ) );
        p.drawLine ( QPointF ( 14.5, 11.5 ), QPointF ( 14.5, 17.5 ) );
        p.drawLine ( QPointF ( 11.5, 14.5 ), QPointF ( 17.5, 14.5 ) );
    }
    else if ( name == "tpl-media" )
    {
        p.drawPolyline ( QPolygonF{ { 7, 13 }, { 12, 13 }, { 17, 8 }, { 17, 24 }, { 12, 19 }, { 7, 19 }, { 7, 13 } } );
        p.drawArc ( QRectF ( 17, 11, 6, 10 ), -60 * 16, 120 * 16 );
    }
    else if ( name == "tpl-ai" )
    {
        QPainterPath s;
        s.moveTo ( 16, 4 );
        s.quadTo ( 17.5, 14.5, 28, 16 );
        s.quadTo ( 17.5, 17.5, 16, 28 );
        s.quadTo ( 14.5, 17.5, 4, 16 );
        s.quadTo ( 14.5, 14.5, 16, 4 );
        p.drawPath ( s );
    }
    else if ( name == "tpl-git" )
    {
        p.drawEllipse ( QPointF ( 10, 9 ), 2.5, 2.5 );
        p.drawEllipse ( QPointF ( 22, 9 ), 2.5, 2.5 );
        p.drawEllipse ( QPointF ( 10, 23 ), 2.5, 2.5 );
        p.drawLine ( QPointF ( 10, 11.5 ), QPointF ( 10, 20.5 ) );
        p.drawLine ( QPointF ( 22, 11.5 ), QPointF ( 10, 20.5 ) );
    }
    else if ( name == "tpl-win" )
    {
        p.drawRoundedRect ( QRectF ( 4.5, 8, 15, 12 ), 2, 2 );
        p.drawRoundedRect ( QRectF ( 12.5, 13, 15, 12 ), 2, 2 );
    }
    else if ( name == "tpl-bolt" )
    {
        QPainterPath path;
        path.moveTo ( 18, 4 );
        path.lineTo ( 8, 18 );
        path.lineTo ( 15, 18 );
        path.lineTo ( 13, 28 );
        path.lineTo ( 25, 13 );
        path.lineTo ( 18, 13 );
        path.closeSubpath ();
        p.drawPath ( path );
    }
    else
    {
        p.drawRoundedRect ( QRectF ( 5, 5, 22, 22 ), 4, 4 );
        p.drawLine ( 5, 11, 27, 11 );
    }
    return QIcon ( image );
}
QIcon applicationIcon ( QString name, const QString& resolvedPath = {} )
{
    name.replace ( '\\', '/' );
    const auto base  = QFileInfo ( name ).completeBaseName ().toLower ();
    const auto asset = base == "firefox" ? QStringLiteral ( "firefox.png" )
                     : base == "chrome"  ? QStringLiteral ( "chrome.png" )
                     : ( base == "wps" || base == "ksolaunch" || base == "et" || base == "wpp" )
                         ? QStringLiteral ( "wps.png" )
                         : QString{};
    QString    assetPath;
    if ( !asset.isEmpty () )
    {
        assetPath = loo_ui::assetPath ( asset );
        if ( !assetPath.startsWith ( ":/" ) )
            return QIcon ( assetPath );
    }
    if ( !resolvedPath.isEmpty () )
    {
        if ( QFileInfo::exists ( resolvedPath ) )
        {
            QFileIconProvider icons;
            const auto        icon = icons.icon ( QFileInfo ( resolvedPath ) );
            if ( !icon.isNull () )
                return icon;
        }
        else
        {
            const auto themedResolved = QIcon::fromTheme ( resolvedPath );
            if ( !themedResolved.isNull () )
                return themedResolved;
        }
    }
    if ( !assetPath.isEmpty () )
    {
        const auto installed = QIcon::fromTheme ( base );
        return installed.isNull () ? QIcon ( assetPath ) : installed;
    }
    const auto executable = QFileInfo::exists ( name ) ? name : QStandardPaths::findExecutable ( name );
    if ( !executable.isEmpty () )
    {
        QFileIconProvider icons;
        const auto        icon = icons.icon ( QFileInfo ( executable ) );
        if ( !icon.isNull () )
            return icon;
    }
    const auto themed = QIcon::fromTheme ( base );
    return themed.isNull () ? glyph ( "application" ) : themed;
}
QString configPath ()
{
    return loo_ui::platform::configPath ();
}

QString readFile ( const QString& path )
{
    QFile file ( path );
    return file.open ( QIODevice::ReadOnly ) ? QString::fromUtf8 ( file.readAll () ) : QString{};
}
const QMap<QString, QString>& builtInNames ()
{
    static const QMap<QString, QString> names{
        { "MouseMiddle", QStringLiteral ( "中键" ) },
        { "MouseBack", QStringLiteral ( "后退" ) },
        { "MouseForward", QStringLiteral ( "前进" ) },
        { "WheelMode", QStringLiteral ( "切换滚轮模式" ) },
        { "VolumeUp", QStringLiteral ( "提高音量" ) },
        { "VolumeDown", QStringLiteral ( "降低音量" ) },
        { "Mute", QStringLiteral ( "静音" ) },
        { "PlayPause", QStringLiteral ( "播放 / 暂停" ) },
        { "NextTrack", QStringLiteral ( "下一曲" ) },
        { "PreviousTrack", QStringLiteral ( "上一曲" ) },
        { "Ring", QStringLiteral ( "Actions Ring" ) },
        { "Lock", QStringLiteral ( "锁定" ) },
        { "None", QStringLiteral ( "无操作" ) }
    };
    return names;
}
QString builtInCode ( const QString& label )
{
    for ( auto it = builtInNames ().cbegin (); it != builtInNames ().cend (); ++it )
        if ( it.value () == label )
            return it.key ();
    return label;
}

QMap<QString, QString> globalBindings ( const QString& text, const QString& section = QStringLiteral ( "global" ) )
{
    QMap<QString, QString> result;
    bool                   global = false;
    for ( const auto& line : text.split ( '\n' ) )
    {
        const auto trimmed = line.trimmed ();
        if ( trimmed.startsWith ( '[' ) )
        {
            global = trimmed.compare ( '[' + section + ']', Qt::CaseInsensitive ) == 0;
            continue;
        }
        if ( !global || trimmed.startsWith ( '#' ) || trimmed.startsWith ( ';' ) )
            continue;
        const auto equal = line.indexOf ( '=' );
        if ( equal > 0 )
            result.insert ( line.left ( equal ).trimmed ().toLower (), line.mid ( equal + 1 ).trimmed () );
    }
    return result;
}

QString replaceGlobalBinding (
    const QString& source,
    const QString& key,
    const QString& value,
    const QString& section = QStringLiteral ( "global" )
)
{
    auto lines = source.split ( '\n' );
    int  begin = -1, end = static_cast<int> ( lines.size () );
    for ( int i = 0; i < lines.size (); ++i )
    {
        const auto trimmed = lines[ i ].trimmed ();
        if ( !trimmed.startsWith ( '[' ) )
            continue;
        if ( begin >= 0 )
        {
            end = i;
            break;
        }
        if ( trimmed.compare ( '[' + section + ']', Qt::CaseInsensitive ) == 0 )
            begin = i;
    }
    const auto replacement = key + QStringLiteral ( " = " ) + value;
    if ( begin < 0 )
    {
        if ( !lines.isEmpty () && lines.back ().isEmpty () )
            lines.removeLast ();
        lines << ( '[' + section + ']' ) << replacement << QString{};
    }
    else
    {
        for ( int i = begin + 1; i < end; ++i )
        {
            const auto equal = lines[ i ].indexOf ( '=' );
            if ( equal > 0 && lines[ i ].left ( equal ).trimmed ().compare ( key, Qt::CaseInsensitive ) == 0 )
            {
                lines[ i ] = replacement;
                return lines.join ( '\n' );
            }
        }
        lines.insert ( end, replacement );
    }
    return lines.join ( '\n' );
}

QString removeConfigSection ( const QString& source, const QString& section )
{
    QStringList result;
    bool        skipping = false;
    for ( const auto& line : source.split ( '\n' ) )
    {
        const auto trimmed = line.trimmed ();
        if ( trimmed.startsWith ( '[' ) )
        {
            skipping = trimmed.compare ( '[' + section + ']', Qt::CaseInsensitive ) == 0;
            if ( skipping )
                continue;
        }
        if ( !skipping )
            result.append ( line );
    }
    while ( !result.isEmpty () && result.back ().trimmed ().isEmpty () )
        result.removeLast ();
    return result.isEmpty () ? QString{} : result.join ( '\n' ) + '\n';
}

QString sanitizeSingleLine ( QString value )
{
    value.replace ( '\r', ' ' );
    value.replace ( '\n', ' ' );
    return value.simplified ();
}

QString titleCaseBaseName ( const QString& key )
{
    QString base = key.trimmed ();
    if ( base.endsWith ( QStringLiteral ( ".exe" ), Qt::CaseInsensitive ) )
        base.chop ( 4 );
    if ( !base.isEmpty () && base[ 0 ].isLetter () )
        base[ 0 ] = base[ 0 ].toUpper ();
    return base.isEmpty () ? key : base;
}

bool isUsefulRemark ( const QString& candidate, const QString& name )
{
    const auto clean = sanitizeSingleLine ( candidate );
    if ( clean.isEmpty () )
        return false;
    if ( clean.contains ( QStringLiteral ( ":\\" ) ) || clean.contains ( QStringLiteral ( ":/" ) )
         || clean.startsWith ( '/' ) || clean.startsWith ( QStringLiteral ( "\\\\" ) ) )
        return false;
    if ( clean.compare ( name.trimmed (), Qt::CaseInsensitive ) == 0 )
        return false;
    const auto nameBase = QFileInfo ( name ).completeBaseName ();
    if ( !nameBase.isEmpty () && clean.compare ( nameBase, Qt::CaseInsensitive ) == 0 )
        return false;
    static const QSet<QString> boilerplate{
        QStringLiteral ( "application" ),
        QStringLiteral ( "setup" ),
        QStringLiteral ( "installer" ),
        QStringLiteral ( "bootstrapper" ),
        QStringLiteral ( "launcher" ),
        QStringLiteral ( "executable" ),
        QStringLiteral ( "program" ),
        QStringLiteral ( "microsoft windows" ),
        QStringLiteral ( "unknown" ),
        QStringLiteral ( "程序" ),
        QStringLiteral ( "应用程序" ),
        QStringLiteral ( "安装程序" ),
    };
    return !boilerplate.contains ( clean.toLower () );
}

struct CuratedAppInfo
{
    QString title;
    QString remark;
};
CuratedAppInfo curatedAppInfo ( const QString& keyOrBase )
{
    QString base = keyOrBase.trimmed ().toLower ();
    if ( base.endsWith ( QStringLiteral ( ".exe" ) ) )
        base.chop ( 4 );
    if ( base == QStringLiteral ( "firefox" ) )
        return { QStringLiteral ( "Mozilla Firefox" ), QStringLiteral ( "网页浏览器 · 拇指滚轮切换标签页" ) };
    if ( base == QStringLiteral ( "chrome" ) )
        return { QStringLiteral ( "Google Chrome" ), QStringLiteral ( "网页浏览器 · 拇指滚轮切换标签页" ) };
    if ( base == QStringLiteral ( "msedge" ) )
        return { QStringLiteral ( "Microsoft Edge" ), QStringLiteral ( "网页浏览器 · 拇指滚轮切换标签页" ) };
    if ( base == QStringLiteral ( "code" ) )
        return { QStringLiteral ( "Visual Studio Code" ), QStringLiteral ( "代码编辑器 · 标签页与导航" ) };
    if ( base == QStringLiteral ( "wps" ) || base == QStringLiteral ( "ksolaunch" ) )
        return { QStringLiteral ( "WPS Office" ), QStringLiteral ( "办公文档 · 横向滚动与缩放" ) };
    if ( base == QStringLiteral ( "wechat" ) || base == QStringLiteral ( "weixin" ) )
        return { QStringLiteral ( "微信" ), {} };
    if ( base == QStringLiteral ( "windowsterminal" ) )
        return { QStringLiteral ( "Windows 终端" ), {} };
    if ( base == QStringLiteral ( "explorer" ) )
        return { QStringLiteral ( "文件资源管理器" ), {} };
    if ( base == QStringLiteral ( "spotify" ) )
        return { QStringLiteral ( "Spotify" ), {} };
    if ( base == QStringLiteral ( "zoom" ) )
        return { QStringLiteral ( "Zoom" ), {} };
    return {};
}

struct SectionMeta
{
    QString title;
    QString note;
};
QMap<QString, SectionMeta> readSectionMeta ( const QString& source )
{
    QMap<QString, SectionMeta> result;
    QString                    current;
    for ( const auto& raw : source.split ( '\n' ) )
    {
        const auto line = raw.trimmed ();
        if ( line.startsWith ( '[' ) && line.endsWith ( ']' ) )
        {
            const auto name = line.mid ( 1, line.size () - 2 ).trimmed ().toLower ();
            if ( name == QStringLiteral ( "global" ) || name == QStringLiteral ( "hotkeys" )
                 || name == QStringLiteral ( "ring" ) || name.startsWith ( QStringLiteral ( "ring/" ) ) )
            {
                current.clear ();
            }
            else
            {
                current = name;
            }
            continue;
        }
        if ( current.isEmpty () || !line.startsWith ( '#' ) )
            continue;
        const auto body = line.mid ( 1 ).trimmed ();
        const int  eq   = body.indexOf ( '=' );
        if ( eq <= 0 )
            continue;
        const auto k = body.left ( eq ).trimmed ().toLower ();
        const auto v = sanitizeSingleLine ( body.mid ( eq + 1 ) );
        if ( k == QStringLiteral ( "title" ) && !v.isEmpty () )
            result[ current ].title = v;
        else if ( k == QStringLiteral ( "note" ) && !v.isEmpty () )
            result[ current ].note = v;
    }
    return result;
}

QString setSectionMeta ( const QString& source, const QString& section, const QString& title, const QString& note )
{
    const auto cleanTitle = sanitizeSingleLine ( title );
    const auto cleanNote  = sanitizeSingleLine ( note );
    auto       lines      = source.split ( '\n' );
    int        headerIdx  = -1;
    int        endIdx     = static_cast<int> ( lines.size () );
    for ( int i = 0; i < lines.size (); ++i )
    {
        const auto trimmed = lines[ i ].trimmed ();
        if ( !trimmed.startsWith ( '[' ) )
            continue;
        if ( headerIdx >= 0 )
        {
            endIdx = i;
            break;
        }
        if ( trimmed.compare ( '[' + section + ']', Qt::CaseInsensitive ) == 0 )
            headerIdx = i;
    }
    if ( headerIdx < 0 )
    {
        while ( !lines.isEmpty () && lines.back ().trimmed ().isEmpty () )
            lines.removeLast ();
        lines.append ( '[' + section + ']' );
        headerIdx = static_cast<int> ( lines.size () ) - 1;
        endIdx    = static_cast<int> ( lines.size () );
    }
    for ( int i = endIdx - 1; i > headerIdx; --i )
    {
        const auto trimmed = lines[ i ].trimmed ();
        if ( !trimmed.startsWith ( '#' ) )
            continue;
        const auto body = trimmed.mid ( 1 ).trimmed ();
        const int  eq   = body.indexOf ( '=' );
        if ( eq <= 0 )
            continue;
        const auto k = body.left ( eq ).trimmed ().toLower ();
        if ( k == QStringLiteral ( "title" ) || k == QStringLiteral ( "note" ) )
            lines.removeAt ( i );
    }
    int insertAt = headerIdx + 1;
    if ( !cleanTitle.isEmpty () )
    {
        lines.insert ( insertAt++, QStringLiteral ( "# title = " ) + cleanTitle );
    }
    if ( !cleanNote.isEmpty () )
    {
        lines.insert ( insertAt++, QStringLiteral ( "# note = " ) + cleanNote );
    }
    return lines.join ( '\n' );
}

bool writeFile ( const QString& path, const QByteArray& data )
{
    QSaveFile file ( path );
    if ( !file.open ( QIODevice::WriteOnly ) )
        return false;
    file.setPermissions ( QFileDevice::ReadOwner | QFileDevice::WriteOwner );
    return file.write ( data ) == data.size () && file.commit ();
}

QString readUiSetting ( const QString& configPath, const QString& key, const QString& fallback = {} )
{
    const auto path   = QFileInfo ( configPath ).absolutePath () + QStringLiteral ( "/ui.settings" );
    const auto prefix = key + QStringLiteral ( "=" );
    for ( const auto& line : readFile ( path ).split ( '\n' ) )
    {
        const auto trimmed = line.trimmed ();
        if ( trimmed.startsWith ( prefix ) )
            return trimmed.mid ( prefix.size () ).trimmed ();
    }
    return fallback;
}

void writeUiSetting ( const QString& configPath, const QString& key, const QString& value )
{
    const auto path    = QFileInfo ( configPath ).absolutePath () + QStringLiteral ( "/ui.settings" );
    auto       lines   = readFile ( path ).split ( '\n' );
    const auto prefix  = key + QStringLiteral ( "=" );
    bool       updated = false;
    for ( auto& line : lines )
    {
        if ( line.trimmed ().startsWith ( prefix ) )
        {
            line    = prefix + value;
            updated = true;
            break;
        }
    }
    if ( !updated )
        lines.append ( prefix + value );
    lines.removeIf (
        [] ( const QString& l )
        {
            return l.trimmed ().isEmpty ();
        }
    );
    writeFile ( path, ( lines.join ( '\n' ) + '\n' ).toUtf8 () );
}

QStringList splitActions ( const QString& sequence )
{
    QStringList result;
    int         depth = 0, begin = 0;
    for ( int i = 0; i < sequence.size (); ++i )
    {
        if ( sequence[ i ] == '(' )
            ++depth;
        else if ( sequence[ i ] == ')' )
            --depth;
        else if ( sequence[ i ] == ';' && depth == 0 )
        {
            result << sequence.mid ( begin, i - begin );
            begin = i + 1;
        }
    }
    if ( begin < sequence.size () )
        result << sequence.mid ( begin );
    return result;
}

struct Task
{
    QString                                                      key;
    QStringList                                                  arguments;
    std::function<void ( bool, const QString&, const QString& )> done;
};

class Reveal final : public QGraphicsEffect
{
    QVariantAnimation motion_;
    QPoint            offset_;
    QPointer<QWidget> target_;
    QPixmap           cache_;
    QPoint            cacheOrigin_;
    QRectF            cacheBounds_;

public:
    explicit Reveal ( QWidget* target, QPoint offset )
        : offset_ ( offset )
        , target_ ( target )
    {
        motion_.setDuration ( 180 );
        motion_.setStartValue ( 0. );
        motion_.setEndValue ( 1. );
        motion_.setEasingCurve ( QEasingCurve::OutCubic );
        connect (
            &motion_,
            &QVariantAnimation::valueChanged,
            this,
            [ this ]
            {
                update ();
            }
        );
        connect (
            &motion_,
            &QVariantAnimation::finished,
            this,
            [ this ]
            {
                cache_ = QPixmap ();
                setEnabled ( false );
                if ( target_ )
                {
                    QPointer<QWidget> w    = target_;
                    QPointer<Reveal>  self = this;
                    QTimer::singleShot (
                        0,
                        w,
                        [ w, self ]
                        {
                            if ( w && self && w->graphicsEffect () == self )
                                w->setGraphicsEffect ( nullptr );
                        }
                    );
                }
            }
        );
    }
    static void enter ( QWidget* target, QPoint offset )
    {
        if ( !target || !target->isVisible ()
             || target->style ()->styleHint ( QStyle::SH_Widget_Animation_Duration, nullptr, target ) == 0 )
            return;
        auto* effect = new Reveal ( target, offset );
        target->setGraphicsEffect ( effect );
        effect->motion_.start ();
    }

protected:
    void draw ( QPainter* p ) override
    {
        const auto t      = motion_.currentValue ().toReal ();
        const auto bounds = sourceBoundingRect ( Qt::LogicalCoordinates );
        if ( cache_.isNull () || cacheBounds_ != bounds )
        {
            cache_       = sourcePixmap ( Qt::LogicalCoordinates, &cacheOrigin_, QGraphicsEffect::NoPad );
            cacheBounds_ = bounds;
        }
        p->save ();
        p->setOpacity ( .38 + .62 * t );
        p->translate ( QPointF ( offset_ ) * ( 1. - t ) );
        p->drawPixmap ( cacheOrigin_, cache_ );
        p->restore ();
    }
};

class BatteryBadge final : public QLabel
{
    std::optional<int> level_;
    bool               receiver_{ true };

public:
    explicit BatteryBadge ( QWidget* parent = nullptr )
        : QLabel ( parent )
    {
        setMinimumHeight ( 34 );
        setSizePolicy ( QSizePolicy::Fixed, QSizePolicy::Fixed );
        setText ( QStringLiteral ( "电量 —" ) );
    }
    void setBatteryLevel ( std::optional<int> pct, bool connected = true, bool boltReceiver = true )
    {
        level_    = pct;
        receiver_ = connected && boltReceiver;
        if ( !connected )
            setText ( QStringLiteral ( "设备未连接" ) );
        else if ( pct.has_value () )
            setText ( QStringLiteral ( "%1%" ).arg ( *pct ) );
        else
            setText ( QStringLiteral ( "电量 —" ) );
        adjustSize ();
        updateGeometry ();
        update ();
    }
    QSize sizeHint () const override
    {
        const int textW = fontMetrics ().horizontalAdvance ( text () );
        if ( level_.has_value () )
            return { 12 + textW + 8 + 11 + ( receiver_ ? 22 : 0 ) + 12, 34 };
        return { std::max ( 84, textW + 24 ), 34 };
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        const QRectF pill = QRectF ( rect () ).adjusted ( .5, .5, -.5, -.5 );
        p.setBrush ( QColor ( "#000000" ) );
        p.setPen ( Qt::NoPen );
        p.drawRoundedRect ( pill, 4, 4 );
        const QColor color = !level_.has_value () ? QColor ( "#c6c6c6" )
                           : *level_ <= 15        ? QColor ( "#f43d3d" )
                           : *level_ <= 30        ? QColor ( "#ffa414" )
                                                  : QColor ( "#79e053" );
        QFont        f     = font ();
        f.setPixelSize ( 13 );
        f.setWeight ( QFont::DemiBold );
        p.setFont ( f );
        p.setPen ( color );
        if ( !level_.has_value () )
        {
            p.drawText ( rect (), Qt::AlignCenter, text () );
            return;
        }
        int       x     = 12;
        const int textW = QFontMetrics ( f ).horizontalAdvance ( text () );
        p.drawText ( QRect ( x, 0, textW + 2, height () ), Qt::AlignVCenter | Qt::AlignLeft, text () );
        x += textW + 8;
        // Solid green filled battery body (matches official20.png / official-full.png)
        const QRectF body ( x, height () / 2. - 6.0, 8.5, 13.0 );
        p.setPen ( Qt::NoPen );
        p.setBrush ( QColor ( "#2c2c2c" ) );
        p.drawRoundedRect ( body, 1.6, 1.6 );
        p.setBrush ( color );
        p.drawRoundedRect ( QRectF ( x + 2.4, body.top () - 2.0, 3.7, 2.0 ), 0.6, 0.6 );
        const double frac = std::clamp ( *level_ / 100.0, 0.12, 1.0 );
        const double fh   = body.height () * frac;
        p.drawRoundedRect ( QRectF ( body.left (), body.bottom () - fh, body.width (), fh ), 1.4, 1.4 );
        x += 16;
        if ( receiver_ )
        {
            // Solid white flat-top rounded hexagon with bold angled Bolt lightning cutout (ref-official20.png)
            QPainterPath hex;
            const double cx = x + 7.5, cy = height () / 2., r = 7.6;
            for ( int i = 0; i < 6; ++i )
            {
                const double  a = i * 3.141592653589793 / 3.0;
                const QPointF pt ( cx + r * std::cos ( a ), cy + r * std::sin ( a ) );
                if ( i == 0 )
                    hex.moveTo ( pt );
                else
                    hex.lineTo ( pt );
            }
            hex.closeSubpath ();
            p.setBrush ( QColor ( "#fbfbfb" ) );
            p.setPen ( QPen ( QColor ( "#fbfbfb" ), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
            p.drawPath ( hex );
            QPainterPath bolt;
            bolt.moveTo ( cx + 1.2, cy - 5.0 );
            bolt.lineTo ( cx - 3.4, cy + 0.6 );
            bolt.lineTo ( cx + 0.2, cy + 0.6 );
            bolt.lineTo ( cx - 1.3, cy + 5.0 );
            bolt.lineTo ( cx + 3.4, cy - 0.6 );
            bolt.lineTo ( cx - 0.2, cy - 0.6 );
            bolt.closeSubpath ();
            p.setPen ( Qt::NoPen );
            p.setBrush ( QColor ( "#000000" ) );
            p.drawPath ( bolt );
        }
    }
};

class HomeDeviceCard final : public QToolButton
{
    QPixmap image_;

public:
    explicit HomeDeviceCard ( QPixmap image, QWidget* parent = nullptr )
        : QToolButton ( parent )
        , image_ ( std::move ( image ) )
    {
        setCursor ( Qt::PointingHandCursor );
        setFixedSize ( 220, 276 );
        setToolButtonStyle ( Qt::ToolButtonIconOnly );
        setAccessibleName ( QStringLiteral ( "MX Master 3S" ) );
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        p.setRenderHint ( QPainter::SmoothPixmapTransform );
        if ( underMouse () || hasFocus () )
        {
            p.setBrush ( QColor ( 255, 255, 255, 10 ) );
            p.setPen ( QPen ( hasFocus () ? QColor ( "#00ead0" ) : QColor ( 255, 255, 255, 28 ), 1 ) );
            p.drawRoundedRect ( QRectF ( rect () ).adjusted ( 4, 4, -4, -4 ), 12, 12 );
        }
        if ( image_.isNull () )
            return;
        const QSizeF target ( 158, 232 );
        const QRectF dst (
            ( width () - target.width () ) / 2.,
            ( height () - target.height () ) / 2.,
            target.width (),
            target.height ()
        );
        p.save ();
        p.translate ( dst.center () + QPointF ( target.width () * .10, target.height () * .08 ) );
        p.scale ( target.width () * .62, target.height () * .50 );
        p.rotate ( -12 );
        QRadialGradient shadow ( 0, 0, 1 );
        shadow.setColorAt ( 0, QColor ( 0, 0, 0, 170 ) );
        shadow.setColorAt ( .65, QColor ( 0, 0, 0, 85 ) );
        shadow.setColorAt ( 1, QColor ( 0, 0, 0, 0 ) );
        p.setBrush ( shadow );
        p.setPen ( Qt::NoPen );
        p.drawEllipse ( QPointF (), 1., 1. );
        p.restore ();
        p.drawPixmap ( dst, image_, QRectF ( image_.rect () ) );
    }
};

class FooterAction final : public QPushButton
{
    QString chevron_;

public:
    FooterAction ( const QString& label, const QString& chevron, QWidget* parent = nullptr )
        : QPushButton ( label, parent )
        , chevron_ ( chevron )
    {
        setCursor ( Qt::PointingHandCursor );
        setMinimumHeight ( 44 );
        setStyleSheet (
            "QPushButton{text-align:left;border:0;border-top:1px solid #262626;background:transparent;padding:0 "
            "10px;font-weight:600;color:#fbfbfb;}QPushButton:hover{color:#00ead0;background:#181818;}"
        );
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        const bool hot = underMouse () || hasFocus ();
        if ( hot )
            p.fillRect ( rect (), QColor ( "#181818" ) );
        p.setPen ( QColor ( "#262626" ) );
        p.drawLine ( 0, 0, width (), 0 );
        QFont f = font ();
        f.setWeight ( QFont::DemiBold );
        f.setPixelSize ( 13 );
        p.setFont ( f );
        p.setPen ( hot ? QColor ( "#00ead0" ) : QColor ( "#fbfbfb" ) );
        p.drawText ( rect ().adjusted ( 10, 0, -32, 0 ), Qt::AlignVCenter | Qt::AlignLeft, text () );
        QFont c = f;
        c.setPixelSize ( 18 );
        p.setFont ( c );
        p.drawText ( rect ().adjusted ( 0, 0, -12, 0 ), Qt::AlignVCenter | Qt::AlignRight, chevron_ );
    }
};

class NavButton final : public QPushButton
{
    QString iconName_;

public:
    NavButton ( const QString& text, QString iconName, QWidget* parent = nullptr )
        : QPushButton ( text, parent )
        , iconName_ ( std::move ( iconName ) )
    {
        setCheckable ( true );
        setProperty ( "navigation", true );
        QFont f = font ();
        f.setPixelSize ( 13 );
        f.setWeight ( QFont::Bold );
        setFont ( f );
        setStyleSheet ( QStringLiteral (
            "QPushButton[navigation=true]{font-size:13px;font-weight:700;padding:0;border:0;background:transparent;}"
        ) );
        setIcon ( glyph ( iconName_ ) );
        setIconSize ( QSize ( 22, 22 ) );
        setCursor ( Qt::PointingHandCursor );
        setMinimumHeight ( 40 );
        setSizePolicy ( QSizePolicy::Minimum, QSizePolicy::Fixed );
        connect (
            this,
            &QPushButton::toggled,
            this,
            [ this ] ( bool on )
            {
                setIcon ( glyph ( iconName_, QColor ( on ? "#000000" : "#fbfbfb" ) ) );
            }
        );
    }
    QSize sizeHint () const override
    {
        QFont f = font ();
        f.setPixelSize ( 13 );
        f.setWeight ( QFont::Bold );
        return { QFontMetrics ( f ).horizontalAdvance ( text () ) + iconSize ().width () + 34, 40 };
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        const bool active = isChecked ();
        const bool hot    = underMouse () || hasFocus ();
        if ( active )
        {
            p.setBrush ( QColor ( "#00ead0" ) );
            p.setPen ( Qt::NoPen );
            p.drawRoundedRect ( QRectF ( rect () ).adjusted ( .5, .5, -.5, -.5 ), 5, 5 );
        }
        else if ( hot )
        {
            p.setBrush ( QColor ( "#242424" ) );
            p.setPen ( Qt::NoPen );
            p.drawRoundedRect ( QRectF ( rect () ).adjusted ( .5, .5, -.5, -.5 ), 5, 5 );
        }
        const int ix = 10, iy = ( height () - iconSize ().height () ) / 2;
        icon ().paint ( &p, QRect ( ix, iy, iconSize ().width (), iconSize ().height () ) );
        QFont f = font ();
        f.setPixelSize ( 13 );
        f.setWeight ( QFont::Bold );
        p.setFont ( f );
        p.setPen ( active ? QColor ( "#000000" ) : hot ? QColor ( "#00ead0" ) : QColor ( "#fbfbfb" ) );
        p.drawText (
            QRect ( ix + iconSize ().width () + 10, 0, width () - ix - iconSize ().width () - 20, height () ),
            Qt::AlignVCenter | Qt::AlignLeft,
            text ()
        );
    }
};

class UndersideMouse final : public QWidget
{
    QPixmap image_;
    int     activeSlot_{ 1 };

public:
    explicit UndersideMouse ( QPixmap image, QWidget* parent = nullptr )
        : QWidget ( parent )
        , image_ ( std::move ( image ) )
    {
        setFixedSize ( 356, 522 );
    }
    void setActiveSlot ( int slot )
    {
        if ( activeSlot_ == slot )
            return;
        activeSlot_ = slot;
        update ();
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        p.setRenderHint ( QPainter::SmoothPixmapTransform );
        if ( image_.isNull () )
            return;
        const QRectF dst ( 8, 8, width () - 16, height () - 16 );
        p.save ();
        p.translate ( dst.center () + QPointF ( 14, 18 ) );
        p.scale ( dst.width () * .52, dst.height () * .47 );
        QRadialGradient shadow ( 0, 0, 1 );
        shadow.setColorAt ( 0, QColor ( 0, 0, 0, 165 ) );
        shadow.setColorAt ( .65, QColor ( 0, 0, 0, 85 ) );
        shadow.setColorAt ( 1, QColor ( 0, 0, 0, 0 ) );
        p.setBrush ( shadow );
        p.setPen ( Qt::NoPen );
        p.drawEllipse ( QPointF (), 1., 1. );
        p.restore ();
        p.drawPixmap ( dst, image_, QRectF ( image_.rect () ) );
        // Dead-center rings measured on MX Master 3S underside (back.png 692x1024):
        // Easy-Switch physical button: (0.386, 0.703)
        // Channel LEDs 1 / 2 / 3: (0.324, 0.653), (0.386, 0.640), (0.443, 0.653)
        const QPointF btn ( dst.left () + dst.width () * 0.386, dst.top () + dst.height () * 0.703 );
        p.setPen ( QPen ( QColor ( "#00ead0" ), 2.5 ) );
        p.setBrush ( QColor ( 0, 234, 208, 45 ) );
        p.drawEllipse ( btn, 12, 12 );
        if ( activeSlot_ >= 1 && activeSlot_ <= 3 )
        {
            constexpr double xs[ 3 ]{ 0.324, 0.386, 0.443 };
            constexpr double ys[ 3 ]{ 0.653, 0.640, 0.653 };
            const QPointF    led (
                dst.left () + dst.width () * xs[ activeSlot_ - 1 ],
                dst.top () + dst.height () * ys[ activeSlot_ - 1 ]
            );
            p.setPen ( QPen ( QColor ( "#fbfbfb" ), 2.0 ) );
            p.setBrush ( Qt::NoBrush );
            p.drawEllipse ( led, 9, 9 );
        }
    }
};

inline QFrame* verticalDivider ( QWidget* parent = nullptr )
{
    auto* line = new QFrame ( parent );
    line->setFixedSize ( 1, 22 );
    line->setStyleSheet ( "background:#3c3c3c;border:0;" );
    return line;
}

class OptionRows final : public QStyledItemDelegate
{
    QComboBox* owner_;

public:
    explicit OptionRows ( QWidget* parent, QComboBox* owner = nullptr )
        : QStyledItemDelegate ( parent )
        , owner_ ( owner )
    {
    }
    QSize sizeHint ( const QStyleOptionViewItem& o, const QModelIndex& i ) const override
    {
        return {
            o.fontMetrics.horizontalAdvance ( i.data ().toString () ) + 64,
            qMax ( 46, o.fontMetrics.height () + 20 )
        };
    }
    void paint ( QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& i ) const override
    {
        const bool active = owner_ ? owner_->currentIndex () == i.row () : bool ( o.state & QStyle::State_Selected );
        const bool hover  = ( o.state & QStyle::State_MouseOver ) || ( owner_ && ( o.state & QStyle::State_Selected ) );
        const auto r      = o.rect.adjusted ( 3, 2, -3, -2 );
        p->save ();
        p->setRenderHint ( QPainter::Antialiasing );
        p->setPen ( Qt::NoPen );
        p->setBrush ( QColor ( active ? "#153834" : hover ? "#303030" : "transparent" ) );
        p->drawRoundedRect ( r, 9, 9 );
        p->setPen ( QColor ( active ? "#38ead6" : "#f2f2f2" ) );
        const bool group  = !owner_ && i.data ( loo_ui::ActionList::Group ).toBool ();
        const auto symbol = owner_ ? QString () : i.data ( loo_ui::ActionList::Symbol ).toString ();
        if ( group )
        {
            p->setPen ( QColor ( "#c8c8c8" ) );
            p->drawText (
                r.adjusted ( 0, 0, -14, 0 ),
                Qt::AlignRight | Qt::AlignVCenter,
                i.data ( loo_ui::ActionList::Collapsed ).toBool () ? "›" : "⌄"
            );
        }
        if ( !symbol.isEmpty () )
            loo_ui::ActionList::paintSymbol ( p, r, symbol );
        const auto label = r.adjusted ( symbol.isEmpty () ? 14 : 62, 0, -36, 0 );
        p->drawText (
            label,
            Qt::AlignVCenter | Qt::AlignLeft,
            o.fontMetrics.elidedText ( i.data ().toString (), Qt::ElideRight, label.width () )
        );
        if ( active )
        {
            p->translate ( r.right () - 21, r.center ().y () );
            p->setPen ( QPen ( QColor ( "#38ead6" ), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
            p->setBrush ( Qt::NoBrush );
            p->drawPolyline ( QPolygonF{ { -6, 0 }, { -2, 4 }, { 6, -4 } } );
        }
        p->restore ();
    }
};

class ChoiceBox final : public QComboBox
{
    QVariantAnimation arrow_;
    void              rotate ( qreal angle )
    {
        arrow_.stop ();
        arrow_.setStartValue ( arrow_.currentValue ().toReal () );
        arrow_.setEndValue ( angle );
        arrow_.start ();
    }

public:
    explicit ChoiceBox ( QWidget* parent )
        : QComboBox ( parent )
    {
        setCursor ( Qt::PointingHandCursor );
        auto* list = new QListView;
        list->setVerticalScrollMode ( QAbstractItemView::ScrollPerPixel );
        list->setMouseTracking ( true );
        list->setCursor ( Qt::PointingHandCursor );
        list->setStyleSheet (
            "QListView{background:#202020;color:#fafafa;border:1px solid #414141;padding:5px;outline:0;}"
        );
        setView ( list );
        setItemDelegate ( new OptionRows ( list, this ) );
        arrow_.setDuration ( 145 );
        arrow_.setEasingCurve ( QEasingCurve::OutCubic );
        connect (
            &arrow_,
            &QVariantAnimation::valueChanged,
            this,
            [ this ]
            {
                update ();
            }
        );
    }
    void showPopup () override
    {
        QComboBox::showPopup ();
        if ( view ()->isVisible () )
            rotate ( 180. );
    }
    void hidePopup () override
    {
        QComboBox::hidePopup ();
        rotate ( 0. );
    }

protected:
    void paintEvent ( QPaintEvent* e ) override
    {
        QComboBox::paintEvent ( e );
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        p.translate ( width () - 19, height () / 2 );
        p.rotate ( arrow_.currentValue ().toReal () );
        p.setPen (
            QPen ( QColor ( hasFocus () ? "#30e2d0" : "#c8c8c8" ), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin )
        );
        p.drawPolyline ( QPolygonF{ { -5, -2 }, { 0, 3 }, { 5, -2 } } );
    }
};

class SensitivityBox final : public QSpinBox
{
    const QList<int>& values_;

public:
    SensitivityBox ( QWidget* parent, const QList<int>& values )
        : QSpinBox ( parent )
        , values_ ( values )
    {
        setButtonSymbols ( QAbstractSpinBox::NoButtons );
        setAlignment ( Qt::AlignCenter );
        setAccessibleName ( QStringLiteral ( "指针速度 DPI" ) );
        setObjectName ( "pointerDpi" );
    }

protected:
    void stepBy ( int steps ) override
    {
        if ( values_.isEmpty () )
        {
            QSpinBox::stepBy ( steps );
            return;
        }
        const auto pos   = std::lower_bound ( values_.begin (), values_.end (), value () );
        int        index = int ( pos - values_.begin () );
        if ( steps > 0 && pos != values_.end () && *pos != value () )
            --index;
        setValue ( values_[ std::clamp ( index + steps, 0, int ( values_.size () ) - 1 ) ] );
        selectAll ();
    }
};

class Toggle final : public QCheckBox
{
public:
    explicit Toggle ( const QString& text, QWidget* parent = nullptr )
        : QCheckBox ( text, parent )
    {
        setMinimumHeight ( 42 );
        setCursor ( Qt::PointingHandCursor );
        animation_.setDuration ( 140 );
        animation_.setEasingCurve ( QEasingCurve::OutCubic );
        connect (
            &animation_,
            &QVariantAnimation::valueChanged,
            this,
            [ this ] ( const QVariant& v )
            {
                position_ = v.toReal ();
                update ();
            }
        );
        connect (
            this,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool checked )
            {
                animation_.stop ();
                if ( !isVisible () )
                {
                    position_ = checked ? 1. : 0.;
                    update ();
                    return;
                }
                animation_.setStartValue ( position_ );
                animation_.setEndValue ( checked ? 1. : 0. );
                animation_.start ();
            }
        );
    }

protected:
    bool hitButton ( const QPoint& p ) const override
    {
        return rect ().contains ( p );
    }
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        p.setOpacity ( isEnabled () ? 1. : .4 );
        p.setPen ( QColor ( "#eeeeee" ) );
        p.drawText ( rect ().adjusted ( 0, 0, -50, 0 ), Qt::AlignVCenter | Qt::AlignLeft, text () );
        const QRectF track ( width () - 40, ( height () - 20 ) / 2., 38, 20 );
        p.setPen ( Qt::NoPen );
        p.setBrush ( isChecked () ? QColor ( "#00ead0" ) : QColor ( "#2c2c2c" ) );
        p.drawRoundedRect ( track, 10, 10 );
        const qreal knobSize = 12.0 + position_ * 2.0;
        const qreal knobX    = track.x () + 4.0 + position_ * 17.0;
        const qreal knobY    = track.y () + 4.0 - position_;
        p.setBrush ( isChecked () ? QColor ( "#141414" ) : QColor ( "#8e8e8e" ) );
        p.drawEllipse ( QRectF ( knobX, knobY, knobSize, knobSize ) );
        if ( hasFocus () )
        {
            p.setBrush ( Qt::NoBrush );
            p.setPen ( QPen ( QColor ( "#00ead0" ), 1 ) );
            p.drawRoundedRect ( track.adjusted ( -3, -3, 3, 3 ), 13, 13 );
        }
    }

private:
    QVariantAnimation animation_;
    qreal             position_{};
};

// Only the embedded editors own text input. On KWin a selection change can
// deliver a preedit reset to the table, which would reopen the current cell
// and recursively move focus between the view and its editor.
class StepTable final : public QTableWidget
{
public:
    explicit StepTable ( QWidget* parent )
        : QTableWidget ( 0, 3, parent )
    {
        setEditTriggers ( QAbstractItemView::NoEditTriggers );
        setAttribute ( Qt::WA_InputMethodEnabled, false );
        viewport ()->setAttribute ( Qt::WA_InputMethodEnabled, false );
    }

protected:
    void inputMethodEvent ( QInputMethodEvent* event ) override
    {
        event->ignore ();
    }
};

class StepNumbers final : public QHeaderView
{
    int           source_ = -1, over_ = -1;
    QElapsedTimer pressed_;

public:
    std::function<void ( int, int )> reorder;
    explicit StepNumbers ( QWidget* parent )
        : QHeaderView ( Qt::Vertical, parent )
    {
        setFixedWidth ( 62 );
        setSectionResizeMode ( QHeaderView::Fixed );
        setDefaultSectionSize ( 56 );
        viewport ()->setCursor ( Qt::OpenHandCursor );
        setAccessibleName ( QStringLiteral ( "按住编号拖动操作排序" ) );
        setToolTip ( QStringLiteral ( "按住编号拖动排序" ) );
    }

protected:
    void paintSection ( QPainter* p, const QRect& r, int i ) const override
    {
        p->save ();
        p->setRenderHint ( QPainter::Antialiasing );
        p->fillRect ( r, QColor ( "#101010" ) );
        if ( i > 0 )
        {
            p->setPen ( QPen ( QColor ( "#2c2c2c" ), 1.5 ) );
            p->drawLine ( r.center ().x (), r.top (), r.center ().x (), r.center ().y () - 19 );
        }
        if ( i + 1 < count () )
        {
            p->setPen ( QPen ( QColor ( "#2c2c2c" ), 1.5 ) );
            p->drawLine ( r.center ().x (), r.center ().y () + 19, r.center ().x (), r.bottom () );
        }
        const QRect circle ( r.center ().x () - 19, r.center ().y () - 19, 38, 38 );
        const bool  active = i == source_ || i == over_;
        p->setPen ( QPen ( active ? QColor ( "#00ead0" ) : QColor ( "#333333" ), 1.2 ) );
        p->setBrush ( active ? QColor ( "#123b38" ) : QColor ( "#191919" ) );
        p->drawEllipse ( circle );
        QFont f = p->font ();
        f.setPixelSize ( 12 );
        f.setWeight ( QFont::Bold );
        p->setFont ( f );
        p->setPen ( active ? QColor ( "#00ead0" ) : QColor ( "#fbfbfb" ) );
        p->drawText ( circle, Qt::AlignCenter, QString::number ( i + 1 ) );
        p->restore ();
    }
    void mousePressEvent ( QMouseEvent* event ) override
    {
        if ( event->button () != Qt::LeftButton )
            return;
        source_ = logicalIndexAt ( event->position ().toPoint () );
        pressed_.start ();
        viewport ()->setCursor ( Qt::ClosedHandCursor );
        viewport ()->update ();
    }
    void mouseMoveEvent ( QMouseEvent* event ) override
    {
        if ( source_ < 0 || pressed_.elapsed () < 60 )
            return;
        over_ = logicalIndexAt ( event->position ().toPoint () );
        viewport ()->update ();
    }
    void mouseReleaseEvent ( QMouseEvent* event ) override
    {
        if ( event->button () != Qt::LeftButton )
            return;
        const int from = source_, to = logicalIndexAt ( event->position ().toPoint () );
        source_ = over_ = -1;
        viewport ()->setCursor ( Qt::OpenHandCursor );
        viewport ()->update ();
        if ( from >= 0 && to >= 0 && from != to && pressed_.elapsed () >= 60 && reorder )
            reorder ( from, to );
    }
};

class RingPreviewWidget final : public QWidget
{
    QStringList labels_;

public:
    explicit RingPreviewWidget ( QWidget* parent = nullptr )
        : QWidget ( parent )
    {
        setObjectName ( QStringLiteral ( "ringPreview" ) );
        setFixedSize ( 380, 360 );
    }
    void setLabels ( const QStringList& labels )
    {
        labels_ = labels;
        update ();
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        const QPointF    center ( width () / 2.0, height () / 2.0 );
        constexpr double orbit = 126.0;
        p.setBrush ( Qt::NoBrush );
        p.setPen ( QPen ( QColor ( "#262626" ), 1.5 ) );
        p.drawEllipse ( center, orbit, orbit );
        constexpr double pi = 3.14159265358979323846;
        QFont            f  = font ();
        f.setPixelSize ( 12 );
        for ( int i = 0; i < 8; ++i )
        {
            const double  angle = ( -90.0 + i * 45.0 ) * pi / 180.0;
            const QPointF pos ( center.x () + orbit * std::cos ( angle ), center.y () + orbit * std::sin ( angle ) );
            const QPointF spokeStart (
                center.x () + 38.0 * std::cos ( angle ),
                center.y () + 38.0 * std::sin ( angle )
            );
            const QPointF spokeEnd (
                center.x () + ( orbit - 26.0 ) * std::cos ( angle ),
                center.y () + ( orbit - 26.0 ) * std::sin ( angle )
            );
            p.setPen ( QPen ( i == 0 ? QColor ( 0, 234, 208, 140 ) : QColor ( "#2c2c2c" ), 1.2 ) );
            p.drawLine ( spokeStart, spokeEnd );
            const QRectF node ( pos.x () - 44.0, pos.y () - 21.0, 88.0, 42.0 );
            p.setBrush ( i == 0 ? QColor ( "#102926" ) : QColor ( "#101010" ) );
            p.setPen ( QPen ( i == 0 ? QColor ( "#00ead0" ) : QColor ( "#2c2c2c" ), i == 0 ? 1.6 : 1.2 ) );
            p.drawRoundedRect ( node, 21.0, 21.0 );
            f.setWeight ( i == 0 ? QFont::Bold : QFont::Medium );
            p.setFont ( f );
            p.setPen ( i == 0 ? QColor ( "#00ead0" ) : QColor ( "#e6e6e6" ) );
            const QString raw  = i < labels_.size () ? labels_[ i ] : QString{};
            const QString text = QFontMetrics ( f ).elidedText ( raw, Qt::ElideRight, 74 );
            p.drawText ( node, Qt::AlignCenter, text );
        }
        p.setBrush ( QColor ( "#161616" ) );
        p.setPen ( QPen ( QColor ( "#2c2c2c" ), 1.5 ) );
        p.drawEllipse ( center, 36.0, 36.0 );
        p.setBrush ( QColor ( "#00ead0" ) );
        p.setPen ( Qt::NoPen );
        p.drawEllipse ( center, 5.0, 5.0 );
    }
};

class AppPickerDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint ( const QStyleOptionViewItem& option, const QModelIndex& index ) const override
    {
        const QString remark = index.data ( Qt::UserRole + 1 ).toString ().trimmed ();
        return { option.rect.width () > 0 ? option.rect.width () : 280, remark.isEmpty () ? 48 : 58 };
    }
    void paint ( QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index ) const override
    {
        p->save ();
        p->setRenderHint ( QPainter::Antialiasing );
        const bool   selected = option.state & QStyle::State_Selected;
        const bool   hover    = option.state & QStyle::State_MouseOver;
        const QRectF bg       = QRectF ( option.rect ).adjusted ( 2, 2, -2, -2 );
        if ( selected )
        {
            p->setBrush ( QColor ( "#153834" ) );
            p->setPen ( Qt::NoPen );
            p->drawRoundedRect ( bg, 8, 8 );
        }
        else if ( hover )
        {
            p->setBrush ( QColor ( "#1c1c1c" ) );
            p->setPen ( Qt::NoPen );
            p->drawRoundedRect ( bg, 8, 8 );
        }
        const QRect r    = option.rect.adjusted ( 10, 0, -10, 0 );
        const QIcon icon = index.data ( Qt::DecorationRole ).value<QIcon> ();
        const QRect iconRect ( r.left (), r.top () + ( r.height () - 28 ) / 2, 28, 28 );
        if ( !icon.isNull () )
            icon.paint ( p, iconRect );

        const QString badge     = index.data ( Qt::UserRole + 2 ).toString ().trimmed ();
        int           rightEdge = r.right ();
        if ( !badge.isEmpty () )
        {
            QFont bf = option.font;
            bf.setPixelSize ( 11 );
            bf.setWeight ( QFont::DemiBold );
            const QFontMetrics bfm ( bf );
            const int          bw = bfm.horizontalAdvance ( badge ) + 12;
            const QRectF       pill ( r.right () - bw, r.top () + ( r.height () - 20 ) / 2.0, bw, 20 );
            p->setPen ( Qt::NoPen );
            p->setBrush ( badge == QStringLiteral ( "已添加" ) ? QColor ( 0, 234, 208, 36 ) : QColor ( "#242424" ) );
            p->drawRoundedRect ( pill, 4, 4 );
            p->setFont ( bf );
            p->setPen ( badge == QStringLiteral ( "已添加" ) ? QColor ( "#00ead0" ) : QColor ( "#8e8e8e" ) );
            p->drawText ( pill, Qt::AlignCenter, badge );
            rightEdge = int ( pill.left () ) - 8;
        }

        const int     textLeft  = iconRect.right () + 12;
        const int     textWidth = std::max ( 0, rightEdge - textLeft );
        const QString name      = index.data ( Qt::DisplayRole ).toString ();
        const QString remark    = index.data ( Qt::UserRole + 1 ).toString ().trimmed ();

        QFont nf = option.font;
        nf.setPixelSize ( 14 );
        nf.setWeight ( QFont::Bold );
        p->setFont ( nf );
        p->setPen ( selected ? QColor ( "#38ead6" ) : QColor ( "#f2f2f2" ) );
        const QFontMetrics nfm ( nf );
        if ( remark.isEmpty () )
        {
            p->drawText (
                QRect ( textLeft, r.top (), textWidth, r.height () ),
                Qt::AlignVCenter | Qt::AlignLeft,
                nfm.elidedText ( name, Qt::ElideRight, textWidth )
            );
        }
        else
        {
            p->drawText (
                QRect ( textLeft, r.top () + 9, textWidth, 20 ),
                Qt::AlignVCenter | Qt::AlignLeft,
                nfm.elidedText ( name, Qt::ElideRight, textWidth )
            );
            QFont rf = option.font;
            rf.setPixelSize ( 12 );
            rf.setWeight ( QFont::Normal );
            p->setFont ( rf );
            p->setPen ( QColor ( "#9a9a9a" ) );
            const QFontMetrics rfm ( rf );
            p->drawText (
                QRect ( textLeft, r.top () + 31, textWidth, 18 ),
                Qt::AlignVCenter | Qt::AlignLeft,
                rfm.elidedText ( remark, Qt::ElideRight, textWidth )
            );
        }
        p->restore ();
    }
};

class Window : public QMainWindow
{
public:
    bool enableTray ( bool forceCloseToTray = false )
    {
#ifdef Q_OS_WIN
        startOnLogin_ = forceCloseToTray;
#else
        if ( forceCloseToTray )
            prefs_.close_to_tray = true;
        if ( closeToTrayToggle_ )
        {
            const QSignalBlocker block ( closeToTrayToggle_ );
            closeToTrayToggle_->setChecked ( prefs_.close_to_tray );
        }
#endif
        if ( !QSystemTrayIcon::isSystemTrayAvailable () )
            return false;
        if ( !tray_ )
        {
            const auto icon =
                windowIcon ().isNull () ? QIcon ( QStringLiteral ( ":/assets/project.png" ) ) : windowIcon ();
            tray_         = new QSystemTrayIcon ( icon, this );
            auto* menu    = new QMenu ( this );
            auto  restore = [ this ]
            {
                showNormal ();
                raise ();
                activateWindow ();
            };
            trayStatusAction_ = menu->addAction ( QStringLiteral ( "设备未连接 · 后台状态未知" ) );
            trayStatusAction_->setEnabled ( false );
            menu->addSeparator ();
            menu->addAction ( QStringLiteral ( "打开设置" ), this, restore );
            trayReloadAction_ = menu->addAction (
                QStringLiteral ( "重载配置" ),
                this,
                [ this ]
                {
                    saveTimer_.stop ();
                    validateDraft ( false );
                }
            );
            trayStartAction_ = menu->addAction (
                QStringLiteral ( "启动后台" ),
                this,
                [ this ]
                {
                    saveTimer_.stop ();
                    validateDraft ( true );
                }
            );
            trayStopAction_ = menu->addAction (
                QStringLiteral ( "停止后台" ),
                this,
                [ this ]
                {
                    submit (
                        { QStringLiteral ( "stop" ),
                            { QStringLiteral ( "stop" ) },
                            [ this ] ( bool ok, const QString&, const QString& error )
                            {
                                message ( ok ? QStringLiteral ( "后台已停止并恢复标准输入。" ) : error, !ok );
                                QTimer::singleShot (
                                    700,
                                    this,
                                    [ this ]
                                    {
                                        refreshAgent ();
                                    }
                                );
                            } }
                    );
                }
            );
            menu->addSeparator ();
            menu->addAction (
                QStringLiteral ( "退出" ),
                this,
                [ this ]
                {
                    if ( tray_ )
                        tray_->hide ();
                    QApplication::quit ();
                }
            );
            tray_->setContextMenu ( menu );
            tray_->setToolTip ( QStringLiteral ( "logi-option-open" ) );
            connect (
                tray_,
                &QSystemTrayIcon::activated,
                this,
                [ restore ] ( QSystemTrayIcon::ActivationReason reason )
                {
                    if ( reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick )
                        restore ();
                }
            );
        }
        tray_->show ();
        updateTraySummary ();
        return true;
    }

#ifdef Q_OS_LINUX
    bool hudNotificationsEnabled () const
    {
        return prefs_.hud_notifications;
    }
    bool closeToTrayEnabled () const
    {
        return prefs_.close_to_tray;
    }
    QString logLevel () const
    {
        return QString::fromStdString ( prefs_.log_level );
    }
    void setHudNotificationsEnabled ( bool on )
    {
        prefs_.hud_notifications = on;
        if ( hudNotifyToggle_ )
        {
            const QSignalBlocker block ( hudNotifyToggle_ );
            hudNotifyToggle_->setChecked ( on );
        }
        saveLinuxPrefs ();
    }
    void setCloseToTrayEnabled ( bool on )
    {
        prefs_.close_to_tray = on;
        if ( closeToTrayToggle_ )
        {
            const QSignalBlocker block ( closeToTrayToggle_ );
            closeToTrayToggle_->setChecked ( on );
        }
        if ( on )
            enableTray ( false );
        saveLinuxPrefs ();
    }
    void setLogLevelPreference ( const QString& level )
    {
        const auto s = level.toStdString ();
        if ( !loo_linux::is_valid_log_level ( s ) )
            return;
        prefs_.log_level = s;
        if ( logLevelCombo_ )
        {
            const QSignalBlocker block ( logLevelCombo_ );
            const int            idx = logLevelCombo_->findData ( level );
            if ( idx >= 0 )
                logLevelCombo_->setCurrentIndex ( idx );
        }
        saveLinuxPrefs ();
    }

#endif
protected:
    void closeEvent ( QCloseEvent* event ) override
    {
#ifdef Q_OS_WIN
        if ( tray_ && tray_->isVisible () &&
#else
        if ( prefs_.close_to_tray && tray_ && tray_->isVisible () &&
#endif
             QSystemTrayIcon::isSystemTrayAvailable () && !qApp->isSavingSession () )
        {
            hide ();
            event->ignore ();
            return;
        }
        QMainWindow::closeEvent ( event );
    }

public:
    explicit Window ( QString config, bool runtime = true, bool refreshOnOpen = true )
        : config_ ( std::move ( config ) )
        , runtime_ ( runtime )
    {
#ifdef Q_OS_LINUX
        if ( runtime_ )
            prefs_ = loo_linux::load_ui_prefs ( loo_linux::ui_prefs_path_for ( config_.toStdString () ) );
#endif
        setWindowTitle ( QString::fromLatin1 ( title ) );
        setWindowFlag ( Qt::FramelessWindowHint );
        resize ( 1240, 800 );
        setMinimumSize ( 1080, 700 );
        cli_          = loo_ui::platform::cliPath ();
        auto* central = new QWidget ( this );
        auto* layout  = new QVBoxLayout ( central );
        layout->setContentsMargins ( 0, 0, 0, 0 );
        layout->setSpacing ( 0 );
        auto* rootRow = new QHBoxLayout;
        rootRow->setContentsMargins ( 0, 0, 0, 0 );
        rootRow->setSpacing ( 0 );
        layout->addLayout ( rootRow, 1 );
        auto* leftShell  = new QWidget ( central );
        auto* leftLayout = new QVBoxLayout ( leftShell );
        leftLayout->setContentsMargins ( 30, 0, 20, 10 );
        leftLayout->setSpacing ( 0 );
        rootRow->addWidget ( leftShell, 1 );
        rightDrawerHost_ = new QWidget ( central );
        rightDrawerHost_->setObjectName ( "rightDrawerHost" );
        rightDrawerHost_->setStyleSheet (
            "QWidget#rightDrawerHost{background:#000000;border-left:1px solid #242424;}"
        );
        auto* rightHostLayout = new QVBoxLayout ( rightDrawerHost_ );
        rightHostLayout->setContentsMargins ( 0, 0, 0, 0 );
        rightHostLayout->setSpacing ( 0 );
        auto* drawerTitleBar = new QWidget ( rightDrawerHost_ );
        drawerTitleBar->setObjectName ( "titleBar" );
        drawerTitleBar->setFixedHeight ( 34 );
        drawerTitleBar->installEventFilter ( this );
        drawerTitleBar->setStyleSheet ( "QWidget#titleBar{background:#141414;}" );
        auto* drawerWinCtrl = new QHBoxLayout ( drawerTitleBar );
        drawerWinCtrl->setContentsMargins ( 0, 0, 0, 0 );
        drawerWinCtrl->setSpacing ( 0 );
        drawerWinCtrl->addStretch ();
        auto* dMin = new QPushButton ( drawerTitleBar );
        dMin->setObjectName ( "drawerMinimizeWindow" );
        dMin->setAccessibleName ( QStringLiteral ( "最小化" ) );
        dMin->setIcon ( glyph ( "minimize" ) );
        dMin->setIconSize ( QSize ( 15, 15 ) );
        dMin->setFixedSize ( 42, 30 );
        dMin->setStyleSheet (
            "QPushButton{border:0;background:transparent;border-radius:4px;padding:0;}QPushButton:hover{background:#"
            "2c2c2c;}"
        );
        drawerWinCtrl->addWidget ( dMin );
        auto* dClose = new QPushButton ( drawerTitleBar );
        dClose->setObjectName ( "drawerCloseWindow" );
        dClose->setAccessibleName ( QStringLiteral ( "关闭窗口" ) );
        dClose->setIcon ( glyph ( "close" ) );
        dClose->setIconSize ( QSize ( 15, 15 ) );
        dClose->setFixedSize ( 42, 30 );
        dClose->setStyleSheet (
            "QPushButton{border:0;background:transparent;border-radius:4px;padding:0;}QPushButton:hover{background:#"
            "c42b1c;}"
        );
        drawerWinCtrl->addWidget ( dClose );
        connect ( dMin, &QPushButton::clicked, this, &QWidget::showMinimized );
        connect ( dClose, &QPushButton::clicked, this, &QWidget::close );
        rightHostLayout->addWidget ( drawerTitleBar );
        rightDrawerStack_ = new QStackedWidget ( rightDrawerHost_ );
        rightHostLayout->addWidget ( rightDrawerStack_, 1 );
        rightDrawerHost_->hide ();
        rootRow->addWidget ( rightDrawerHost_ );
        auto* titleBar = new QWidget ( leftShell );
        titleBar->setObjectName ( "titleBar" );
        titleBar->setFixedHeight ( 34 );
        titleBar->installEventFilter ( this );
        titleBar_            = titleBar;
        auto* windowControls = new QHBoxLayout ( titleBar );
        windowControls->setContentsMargins ( 0, 0, 0, 0 );
        windowControls->setSpacing ( 0 );
        windowControls->addStretch ();
        auto* minimize = new QPushButton ( titleBar );
        minimize->setObjectName ( "minimizeWindow" );
        minimize->setAccessibleName ( QStringLiteral ( "最小化" ) );
        minimize->setIcon ( glyph ( "minimize" ) );
        minimize->setIconSize ( QSize ( 15, 15 ) );
        minimize->setFixedSize ( 42, 30 );
        windowControls->addWidget ( minimize );
        auto* closeWindow = new QPushButton ( titleBar );
        closeWindow->setObjectName ( "closeWindow" );
        closeWindow->setAccessibleName ( QStringLiteral ( "关闭窗口" ) );
        closeWindow->setIcon ( glyph ( "close" ) );
        closeWindow->setIconSize ( QSize ( 15, 15 ) );
        closeWindow->setFixedSize ( 42, 30 );
        windowControls->addWidget ( closeWindow );
        connect ( minimize, &QPushButton::clicked, this, &QWidget::showMinimized );
        connect ( closeWindow, &QPushButton::clicked, this, &QWidget::close );
        leftLayout->addWidget ( titleBar );
        auto* headerWidget = new QWidget ( leftShell );
        headerWidget->setObjectName ( "pageHeader" );
        headerWidget->installEventFilter ( this );
        auto* header = new QHBoxLayout ( headerWidget );
        header->setContentsMargins ( 0, 2, 0, 12 );
        header->setSpacing ( 12 );
        auto* home = new QPushButton ( leftShell );
        home->setObjectName ( "homeNavigation" );
        home->setIcon ( glyph ( "back" ) );
        home->setIconSize ( QSize ( 28, 28 ) );
        home->setProperty ( "iconButton", true );
        home->setFixedSize ( 40, 44 );
        home->setAccessibleName ( QStringLiteral ( "返回首页" ) );
        header->addWidget ( home );
        auto* heading = new QLabel ( QStringLiteral ( "MX Master 3S" ), leftShell );
        heading_      = heading;
        heading->setStyleSheet ( QStringLiteral ( "font-size:34px;font-weight:700;" ) );
        header->addWidget ( heading );
        header->addStretch ();
        auto* refresh = new QPushButton ( QStringLiteral ( "刷新设备" ), leftShell );
        refresh->setIcon ( glyph ( "refresh" ) );
        refresh->setProperty ( "headerAction", true );
        header->addWidget ( refresh );
        auto* smart = new QPushButton ( leftShell );
        smart->setObjectName ( "navSmart" );
        smart->setIcon ( glyph ( "smart" ) );
        smart->setToolTip ( QStringLiteral ( "Smart Actions" ) );
        smart->setAccessibleName ( smart->toolTip () );
        header->addWidget ( smart );
        auto* ring = new QPushButton ( leftShell );
        ring->setObjectName ( "navRing" );
        ring->setIcon ( glyph ( "ring" ) );
        ring->setToolTip ( QStringLiteral ( "Actions Ring" ) );
        ring->setAccessibleName ( ring->toolTip () );
        header->addWidget ( ring );
        auto* settingsShortcut = new QPushButton ( leftShell );
        settingsShortcut->setObjectName ( "homeSettings" );
        settingsShortcut->setIcon ( glyph ( "settings" ) );
        settingsShortcut->setToolTip ( QStringLiteral ( "设置" ) );
        settingsShortcut->setAccessibleName ( settingsShortcut->toolTip () );
        auto* homeDiv1 = verticalDivider ( leftShell );
        auto* homeDiv2 = verticalDivider ( leftShell );
        header->insertWidget ( header->indexOf ( smart ), homeDiv1 );
        header->addSpacing ( 6 );
        header->addWidget ( homeDiv2 );
        header->addWidget ( settingsShortcut );
        for ( auto* button : { smart, ring, settingsShortcut } )
        {
            button->setProperty ( "iconButton", true );
            button->setFixedSize ( 44, 44 );
            button->setIconSize ( QSize ( 26, 26 ) );
        }
        profileHost_ = new QWidget ( leftShell );
        profileBar_  = new QHBoxLayout ( profileHost_ );
        profileBar_->setContentsMargins ( 0, 0, 0, 0 );
        profileBar_->setSpacing ( 8 );
        header->addWidget ( profileHost_ );
        smartTools_ = new QWidget ( leftShell );
        smartTools_->hide ();
        header->addWidget ( smartTools_ );
        headerInset_ = new QWidget ( leftShell );
        headerInset_->setFixedWidth ( 0 );
        header->addWidget ( headerInset_ );
        leftLayout->addWidget ( headerWidget );
        device_  = new QLabel ( QStringLiteral ( "设备未连接" ), leftShell );
        profile_ = new ChoiceBox ( leftShell );
        profile_->setObjectName ( QStringLiteral ( "profile" ) );
        profile_->addItem ( QStringLiteral ( "全局设置" ), QStringLiteral ( "global" ) );
        profile_->hide ();
        addAppDrawer_ = buildAddAppDrawer ();
        rightDrawerStack_->addWidget ( addAppDrawer_ );
        auto* body = new QHBoxLayout;
        body->setSpacing ( 12 );
        leftLayout->addLayout ( body, 1 );
        auto* navigationWidget = new QWidget;
        navigation_            = navigationWidget;
        navigationWidget->setSizePolicy ( QSizePolicy::Fixed, QSizePolicy::Preferred );
        auto* navigation = new QVBoxLayout ( navigationWidget );
        navigation->setContentsMargins ( 0, 0, 12, 0 );
        navigation->setSpacing ( 15 );
        navigation->addStretch ();
        body->addWidget ( navigationWidget );
        auto* tabs = new QTabWidget ( leftShell );
        tabs->setObjectName ( QStringLiteral ( "pages" ) );
        tabs->tabBar ()->hide ();
        pages_ = tabs;
        body->addWidget ( tabs, 1 );
        tabs->addTab ( settingsPage (), QStringLiteral ( "Point & scroll" ) );
        tabs->addTab ( mappingsPage (), QStringLiteral ( "Buttons & gestures" ) );
        tabs->addTab ( smartPage (), QStringLiteral ( "Smart Actions" ) );
        tabs->addTab ( ringPage (), QStringLiteral ( "Actions Ring" ) );
        tabs->addTab ( advancedPage (), QStringLiteral ( "Configuration" ) );
#ifdef Q_OS_LINUX
        pairingPage_ = new loo_ui::linux_panel::PairingPage (
            [ this ] (
                const QString&                                               key,
                const QStringList&                                           args,
                std::function<void ( bool, const QString&, const QString& )> cb
            )
            {
                submit ( { key, args, std::move ( cb ) } );
            },
            [ this ] ( unsigned slot )
            {
                submit (
                    { QStringLiteral ( "switch-host" ),
                        { QStringLiteral ( "switch-host" ), QString::number ( slot ) },
                        [ this, slot ] ( bool ok, const QString&, const QString& error )
                        {
                            message ( ok ? QStringLiteral ( "已请求切换至主机槽位 %1。" ).arg ( slot ) : error, !ok );
                            if ( ok )
                            {
                                notifyHud (
                                    QStringLiteral ( "Easy-Switch 主机切换" ),
                                    QStringLiteral ( "已切换至主机槽位 %1" ).arg ( slot )
                                );
                                QTimer::singleShot (
                                    1200,
                                    this,
                                    [ this ]
                                    {
                                        refreshAll ();
                                        if ( pairingPage_ )
                                            pairingPage_->refresh ();
                                    }
                                );
                            }
                        } }
                );
            }
        );
        tabs->addTab ( pairingPage_, QStringLiteral ( "Easy-Switch" ) );
        flowPage_ = new loo_ui::linux_panel::FlowPage (
            prefs_,
            [ this ] ( const QString& titleText, const QString& bodyText )
            {
                notifyHud ( titleText, bodyText );
            },
            [ this ] ( const loo_linux::UiPrefs& updated )
            {
                prefs_ = updated;
                saveLinuxPrefs ();
            }
        );
        tabs->addTab ( flowPage_, QStringLiteral ( "Flow" ) );
#else
        auto* easy  = new QWidget;
        auto* hosts = new QHBoxLayout ( easy );
        hosts->setSpacing ( 0 );
        hosts->addStretch ();
        auto* underside = new UndersideMouse ( loo_ui::assetPixmap ( "back.png" ) );
        hosts->addWidget ( underside, 0, Qt::AlignVCenter );
        auto* panel = new QWidget;
        panel->setFixedWidth ( 356 );
        panel->setStyleSheet ( "QWidget#easyPanel{background:#000000;border-radius:6px;}" );
        panel->setObjectName ( "easyPanel" );
        auto* column = new QVBoxLayout ( panel );
        column->setContentsMargins ( 0, 0, 0, 0 );
        column->setSpacing ( 0 );
        auto* easyHead = new QWidget ( panel );
        easyHead->setObjectName ( "easyHead" );
        easyHead->setStyleSheet (
            "QWidget#easyHead{background:#181818;border-top-left-radius:6px;border-top-right-radius:6px;}"
        );
        auto* easyHeadLayout = new QVBoxLayout ( easyHead );
        easyHeadLayout->setContentsMargins ( 28, 22, 28, 20 );
        easyHeadLayout->setSpacing ( 6 );
        auto* easyTitle = new QLabel ( QStringLiteral ( "Easy-Switch" ), easyHead );
        easyTitle->setStyleSheet ( "color:#fbfbfb;font-size:21px;font-weight:700;background:transparent;border:0;" );
        auto* easySub = new QLabel ( QStringLiteral ( "按下 Easy-Switch 按钮，在已配对电脑之间切换。" ), easyHead );
        easySub->setWordWrap ( true );
        easySub->setStyleSheet ( "color:#c6c6c6;font-size:13px;background:transparent;border:0;" );
        easyHeadLayout->addWidget ( easyTitle );
        easyHeadLayout->addWidget ( easySub );
        column->addWidget ( easyHead );
        QList<QLabel*> badges, descriptions;
        for ( int n = 1; n <= 3; ++n )
        {
            auto*      row     = new QWidget ( panel );
            const auto rowName = QStringLiteral ( "easyRow%1" ).arg ( n );
            row->setObjectName ( rowName );
            row->setStyleSheet (
                n < 3
                    ? QStringLiteral ( "QWidget#%1{background:#000000;}" ).arg ( rowName )
                    : QStringLiteral (
                          "QWidget#%1{background:#000000;border-bottom-left-radius:6px;border-bottom-right-radius:6px;}"
                      )
                          .arg ( rowName )
            );
            auto* line = new QHBoxLayout ( row );
            line->setContentsMargins ( 28, 16, 22, 16 );
            line->setSpacing ( 20 );
            auto* badge = new QLabel ( QString::number ( n ), row );
            badge->setFixedSize ( 38, 38 );
            badge->setAlignment ( Qt::AlignCenter );
            auto* description = new QLabel ( row );
            description->setTextFormat ( Qt::PlainText );
            description->setWordWrap ( true );
            line->addWidget ( badge );
            line->addWidget ( description, 1 );
            row->setMinimumHeight ( 86 );
            badges.append ( badge );
            descriptions.append ( description );
            column->addWidget ( row );
        }
        auto displayHosts = [ badges, descriptions, underside ] ( const QJsonArray& data )
        {
            bool hasCurrent = false;
            for ( const auto& item : data )
                if ( item.toObject ().value ( "current" ).toBool () )
                    hasCurrent = true;
            int activeSlot = 1;
            for ( int n = 0; n < 3; ++n )
            {
                QJsonObject host;
                for ( const auto& item : data )
                    if ( item.toObject ().value ( "slot" ).toInt () == n + 1 )
                        host = item.toObject ();
                const bool current   = host.value ( "current" ).toBool () || ( !hasCurrent && n == 0 );
                const auto paired    = host.value ( "paired" );
                const auto transport = host.value ( "transport" ).toString ();
                if ( current )
                    activeSlot = n + 1;
                badges[ n ]->setStyleSheet (
                    current
                        ? "background:#00ead0;color:#000000;border-radius:19px;font-weight:700;font-size:14px;border:0;"
                        : "background:transparent;border:1px solid "
                          "#484848;color:#6e6e6e;border-radius:19px;font-size:14px;"
                );
                descriptions[ n ]->setStyleSheet (
                    current ? "color:#ffffff;font-size:13px;font-weight:400;background:transparent;border:0;"
                            : "color:#6e6e6e;font-size:14px;background:transparent;border:0;"
                );
                const QString conn = transport.isEmpty () ? QStringLiteral ( "Bolt 接收器" ) : transport;
                if ( current )
                {
                    descriptions[ n ]->setTextFormat ( Qt::RichText );
                    descriptions[ n ]->setText ( QStringLiteral (
                        "<div style='line-height:1.35;'>"
                        "<span style='font-size:15px;font-weight:700;color:#ffffff;'>%1</span><br>"
                        "<span style='font-size:13px;font-weight:400;color:#dcdcdc;'>%2<br>%3</span>"
                        "</div>"
                    )
                            .arg (
                                QSysInfo::machineHostName ().toUpper ().toHtmlEscaped (),
                                QSysInfo::prettyProductName ().toHtmlEscaped (),
                                conn.toHtmlEscaped ()
                            ) );
                }
                else
                {
                    descriptions[ n ]->setTextFormat ( Qt::PlainText );
                    descriptions[ n ]->setText (
                        !paired.isBool ()  ? QStringLiteral ( "没有已配对的电脑" )
                        : paired.toBool () ? QStringLiteral ( "已配对的电脑" )
                                           : QStringLiteral ( "没有已配对的电脑" )
                    );
                }
            }
            underside->setActiveSlot ( activeSlot );
        };
        displayHosts ( {} );
        hosts->addSpacing ( -18 );
        hosts->addWidget ( panel, 0, Qt::AlignVCenter );
        hosts->addStretch ();
        tabs->addTab ( easy, QStringLiteral ( "Easy-Switch" ) );
        connect (
            tabs,
            &QTabWidget::currentChanged,
            this,
            [ this, displayHosts ] ( int index )
            {
                if ( index == 5 && runtime_ )
                    submit (
                        { "hosts",
                            { "hosts-json" },
                            [ displayHosts ] ( bool ok, const QString& output, const QString& )
                            {
                                displayHosts (
                                    ok ? QJsonDocument::fromJson ( output.toUtf8 () ).array () : QJsonArray{}
                                );
                            } }
                    );
            }
        );
        auto* winFlow       = new QWidget;
        auto* winFlowLayout = new QVBoxLayout ( winFlow );
        winFlowLayout->setContentsMargins ( 48, 22, 48, 20 );
        winFlowLayout->setSpacing ( 14 );
        auto* flowTitle = new QLabel ( QStringLiteral ( "Flow" ), winFlow );
        flowTitle->setStyleSheet ( "font-size:24px;font-weight:700;color:#fbfbfb;" );
        winFlowLayout->addWidget ( flowTitle );
        auto* flowCard = new QWidget ( winFlow );
        flowCard->setStyleSheet ( "QWidget#flowCard{background:#000000;border:1px solid #242424;border-radius:8px;}" );
        flowCard->setObjectName ( "flowCard" );
        auto* flowCardLayout = new QVBoxLayout ( flowCard );
        flowCardLayout->setContentsMargins ( 24, 20, 24, 20 );
        flowCardLayout->setSpacing ( 14 );
        auto* flowToggle = new Toggle ( QStringLiteral ( "启用 Flow 跨电脑控制" ), flowCard );
        flowToggle->setObjectName ( "flowEnabledToggle" );
        flowCardLayout->addWidget ( flowToggle );
        auto* flowDesc = new QLabel (
            QStringLiteral ( "将指针移至屏幕边缘即可在已配对的电脑间无缝切换，并同步 UTF-8 剪贴板。" ),
            flowCard
        );
        flowDesc->setWordWrap ( true );
        flowDesc->setStyleSheet ( "color:#c6c6c6;font-size:13px;" );
        flowCardLayout->addWidget ( flowDesc );
        auto* stageRow = new QHBoxLayout;
        stageRow->setSpacing ( 16 );
        stageRow->addStretch ();
        auto makeScreenBox = [ flowCard ] ( const QString& name, const QString& sub, bool primary )
        {
            auto* box = new QWidget ( flowCard );
            box->setFixedSize ( 210, 122 );
            box->setObjectName ( primary ? QStringLiteral ( "flowLocalBox" ) : QStringLiteral ( "flowPeerBox" ) );
            box->setStyleSheet (
                primary ? "QWidget#flowLocalBox{background:#102926;border:2px solid #00ead0;border-radius:8px;}"
                        : "QWidget#flowPeerBox{background:#141414;border:1px dashed #4a4a4a;border-radius:8px;}"
            );
            auto* bl = new QVBoxLayout ( box );
            bl->setAlignment ( Qt::AlignCenter );
            auto* n = new QLabel ( name, box );
            n->setAlignment ( Qt::AlignCenter );
            n->setObjectName ( primary ? QStringLiteral ( "flowLocalName" ) : QStringLiteral ( "flowPeerName" ) );
            n->setStyleSheet (
                primary ? "color:#fbfbfb;font-size:15px;font-weight:700;background:transparent;border:none;"
                        : "color:#c6c6c6;font-size:14px;background:transparent;border:none;"
            );
            auto* s = new QLabel ( sub, box );
            s->setAlignment ( Qt::AlignCenter );
            s->setObjectName ( primary ? QStringLiteral ( "flowLocalSub" ) : QStringLiteral ( "flowPeerSub" ) );
            s->setStyleSheet ( "color:#9a9a9a;font-size:12px;background:transparent;border:none;" );
            bl->addWidget ( n );
            bl->addWidget ( s );
            return box;
        };
        stageRow->addWidget ( makeScreenBox ( QSysInfo::machineHostName (), QStringLiteral ( "本机 · 在线" ), true ) );
        stageRow->addWidget (
            makeScreenBox ( QStringLiteral ( "未配对电脑" ), QStringLiteral ( "等待发现对端" ), false )
        );
        stageRow->addStretch ();
        flowCardLayout->addLayout ( stageRow );
        auto* flowCfgRow = new QHBoxLayout;
        flowCfgRow->setSpacing ( 12 );
        flowCfgRow->addWidget ( new QLabel ( QStringLiteral ( "共享 PIN" ), flowCard ) );
        auto* flowPin = new QLineEdit ( flowCard );
        flowPin->setObjectName ( "flowPin" );
        flowPin->setPlaceholderText ( QStringLiteral ( "输入或生成共享 PIN" ) );
        flowPin->setEchoMode ( QLineEdit::Password );
        flowPin->setMaximumWidth ( 200 );
        auto* flowGenPin = new QPushButton ( QStringLiteral ( "生成 PIN" ), flowCard );
        flowGenPin->setObjectName ( "generateFlowPin" );
        flowCfgRow->addWidget ( flowPin );
        flowCfgRow->addWidget ( flowGenPin );
        flowCfgRow->addSpacing ( 12 );
        flowCfgRow->addWidget ( new QLabel ( QStringLiteral ( "切换边缘" ), flowCard ) );
        auto* flowEdge = new ChoiceBox ( flowCard );
        flowEdge->setObjectName ( "flowEdge" );
        flowEdge->addItem ( QStringLiteral ( "右" ), QStringLiteral ( "right" ) );
        flowEdge->addItem ( QStringLiteral ( "左" ), QStringLiteral ( "left" ) );
        flowEdge->addItem ( QStringLiteral ( "上" ), QStringLiteral ( "top" ) );
        flowEdge->addItem ( QStringLiteral ( "下" ), QStringLiteral ( "bottom" ) );
        flowCfgRow->addWidget ( flowEdge );
        flowCfgRow->addStretch ();
        flowCardLayout->addLayout ( flowCfgRow );
        auto* flowPeerRow = new QHBoxLayout;
        flowPeerRow->setSpacing ( 12 );
        flowPeerRow->addWidget ( new QLabel ( QStringLiteral ( "对端地址" ), flowCard ) );
        auto* flowPeerHost = new QLineEdit ( flowCard );
        flowPeerHost->setObjectName ( "flowPeerHost" );
        flowPeerHost->setPlaceholderText ( QStringLiteral ( "例如 192.168.1.20" ) );
        auto* flowPeerPort = new QSpinBox ( flowCard );
        flowPeerPort->setObjectName ( "flowPeerPort" );
        flowPeerPort->setRange ( 1, 65535 );
        flowPeerPort->setValue ( 59835 );
        flowPeerPort->setButtonSymbols ( QAbstractSpinBox::NoButtons );
        flowPeerPort->setFixedWidth ( 84 );
        auto* flowDiscover = new QPushButton ( QStringLiteral ( "广播发现" ), flowCard );
        flowDiscover->setObjectName ( "discoverFlowPeers" );
        auto* flowPing = new QPushButton ( QStringLiteral ( "Ping" ), flowCard );
        flowPing->setObjectName ( "pingFlowPeer" );
        flowPeerRow->addWidget ( flowPeerHost, 1 );
        flowPeerRow->addWidget ( flowPeerPort );
        flowPeerRow->addWidget ( flowDiscover );
        flowPeerRow->addWidget ( flowPing );
        flowCardLayout->addLayout ( flowPeerRow );
        auto* flowClip = new Toggle ( QStringLiteral ( "跨电脑复制粘贴（剪贴板同步）" ), flowCard );
        flowClip->setObjectName ( "flowClipboardToggle" );
        flowClip->setChecked ( true );
        flowCardLayout->addWidget ( flowClip );
        auto* flowStatus =
            new QLabel ( QStringLiteral ( "Flow 局域网服务未启动 · 可通过 UDP 59836 自动发现对端" ), flowCard );
        flowStatus->setObjectName ( "flowStatus" );
        flowStatus->setWordWrap ( true );
        flowStatus->setStyleSheet ( "color:#9a9a9a;font-size:12px;" );
        flowCardLayout->addWidget ( flowStatus );
        auto winSettingsPath = [ this ]
        {
            return QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/ui.settings" );
        };
        auto loadWinFlow = [ this, winSettingsPath, flowPin, flowEdge, flowPeerHost, flowPeerPort, flowClip ]
        {
            const auto text = readFile ( winSettingsPath () );
            for ( const auto& line : text.split ( '\n' ) )
            {
                const auto eq = line.indexOf ( '=' );
                if ( eq <= 0 )
                    continue;
                const auto k = line.left ( eq ).trimmed (), v = line.mid ( eq + 1 ).trimmed ();
                if ( k == "flow.pin" )
                    flowPin->setText ( v );
                else if ( k == "flow.share_clipboard" )
                    flowClip->setChecked ( v != "0" && v.compare ( "false", Qt::CaseInsensitive ) != 0 );
                else if ( k == "flow.peer" )
                {
                    const auto parts = v.split ( '|' );
                    if ( parts.size () >= 5 )
                    {
                        flowPeerHost->setText ( parts[ 2 ] );
                        if ( parts[ 3 ].toInt () > 0 )
                            flowPeerPort->setValue ( parts[ 3 ].toInt () );
                        const int idx = flowEdge->findData ( parts[ 4 ] );
                        if ( idx >= 0 )
                            flowEdge->setCurrentIndex ( idx );
                    }
                }
            }
        };
        auto saveWinFlow =
            [ this, winSettingsPath, flowToggle, flowPin, flowEdge, flowPeerHost, flowPeerPort, flowClip ]
        {
            if ( !runtime_ )
                return;
            auto lines  = readFile ( winSettingsPath () ).split ( '\n' );
            auto upsert = [ & ] ( const QString& key, const QString& val )
            {
                const auto prefix = key + QStringLiteral ( "=" );
                for ( auto& l : lines )
                    if ( l.trimmed ().startsWith ( prefix ) )
                    {
                        l = prefix + val;
                        return;
                    }
                lines.append ( prefix + val );
            };
            upsert ( "flow.enabled", flowToggle->isChecked () ? "1" : "0" );
            upsert ( "flow.share_clipboard", flowClip->isChecked () ? "1" : "0" );
            upsert ( "flow.pin", flowPin->text ().trimmed () );
            const auto host = flowPeerHost->text ().trimmed ();
            if ( !host.isEmpty () )
                upsert (
                    "flow.peer",
                    QStringLiteral ( "peer|%1|%1|%2|%3|1|1920x1080" )
                        .arg ( host )
                        .arg ( flowPeerPort->value () )
                        .arg ( flowEdge->currentData ().toString () )
                );
            lines.removeIf (
                [] ( const QString& l )
                {
                    return l.trimmed ().isEmpty ();
                }
            );
            writeFile ( winSettingsPath (), ( lines.join ( '\n' ) + '\n' ).toUtf8 () );
        };
        loadWinFlow ();
        auto* winFlowPeerName = flowCard->findChild<QLabel*> ( "flowPeerName" );
        auto* winFlowPeerSub  = flowCard->findChild<QLabel*> ( "flowPeerSub" );
        connect (
            flowGenPin,
            &QPushButton::clicked,
            this,
            [ flowPin, saveWinFlow ]
            {
                static constexpr char chars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
                std::srand ( unsigned ( QTime::currentTime ().msecsSinceStartOfDay () ) );
                QString pin;
                for ( int i = 0; i < 12; ++i )
                    pin.append ( QLatin1Char ( chars[ std::rand () % ( sizeof ( chars ) - 1 ) ] ) );
                flowPin->setText ( pin );
                saveWinFlow ();
            }
        );
        connect (
            flowToggle,
            &QCheckBox::toggled,
            this,
            [ this, flowToggle, flowPin, flowStatus, winFlowPeerName, winFlowPeerSub, saveWinFlow ] ( bool on )
            {
                if ( !on )
                {
                    winFlow_.stop ();
                    flowStatus->setText ( QStringLiteral ( "Flow 局域网服务已停止" ) );
                    saveWinFlow ();
                    return;
                }
                const auto pin = flowPin->text ().trimmed ().toStdString ();
                if ( pin.empty () )
                {
                    const QSignalBlocker b ( flowToggle );
                    flowToggle->setChecked ( false );
                    flowStatus->setText ( QStringLiteral ( "请先输入或生成共享 PIN。" ) );
                    return;
                }
                loo_flow::Controller::Callbacks cb;
                cb.on_discovered =
                    [ this, flowStatus, winFlowPeerName, winFlowPeerSub ] ( const loo_flow::DiscoveredPeer& peer )
                {
                    const auto name = QString::fromUtf8 ( peer.name.data (), int ( peer.name.size () ) );
                    const auto host = QString::fromUtf8 ( peer.host.data (), int ( peer.host.size () ) );
                    QMetaObject::invokeMethod (
                        this,
                        [ flowStatus, winFlowPeerName, winFlowPeerSub, name, host, port = peer.port ]
                        {
                            if ( winFlowPeerName )
                                winFlowPeerName->setText ( name.isEmpty () ? host : name );
                            if ( winFlowPeerSub )
                                winFlowPeerSub->setText ( QStringLiteral ( "%1:%2 · 在线" ).arg ( host ).arg ( port ) );
                            flowStatus->setText (
                                QStringLiteral ( "已发现对端：%1 (%2:%3)" ).arg ( name, host ).arg ( port )
                            );
                        },
                        Qt::QueuedConnection
                    );
                };
                const auto local = loo_flow::local_computer_name_utf8 ();
                if ( !winFlow_.start ( 59835, pin, local, local, 1920, 1080, std::move ( cb ), true, 59836 ) )
                {
                    const QSignalBlocker b ( flowToggle );
                    flowToggle->setChecked ( false );
                    flowStatus->setText (
                        QStringLiteral ( "启动 Flow 服务失败（请检查 TCP 59835 / UDP 59836 端口）。" )
                    );
                    return;
                }
                winFlow_.broadcast_presence ( 59836 );
                flowStatus->setText ( QStringLiteral ( "Flow 服务运行中（TCP %1 · UDP %2）" )
                        .arg ( winFlow_.bound_port () )
                        .arg ( winFlow_.bound_udp_port () ) );
                saveWinFlow ();
            }
        );
        connect (
            flowDiscover,
            &QPushButton::clicked,
            this,
            [ this, flowStatus ]
            {
                if ( !winFlow_.running () )
                {
                    flowStatus->setText ( QStringLiteral ( "请先启用 Flow 跨电脑控制。" ) );
                    return;
                }
                const bool ok = winFlow_.broadcast_presence ( 59836 );
                flowStatus->setText (
                    ok ? QStringLiteral ( "已发送局域网发现广播（UDP 59836）。" ) : QStringLiteral ( "广播发送失败。" )
                );
            }
        );
        connect (
            flowPing,
            &QPushButton::clicked,
            this,
            [ this, flowPeerHost, flowPeerPort, flowPin, flowStatus, saveWinFlow ]
            {
                const auto host = flowPeerHost->text ().trimmed ().toStdString ();
                const auto pin  = flowPin->text ().trimmed ().toStdString ();
                if ( host.empty () || pin.empty () )
                {
                    flowStatus->setText ( QStringLiteral ( "请输入对端地址与共享 PIN。" ) );
                    return;
                }
                const bool ok = winFlow_.ping_peer ( host, unsigned ( flowPeerPort->value () ), pin, 800 );
                flowStatus->setText (
                    ok ? QStringLiteral ( "Ping %1:%2 成功（HMAC 校验通过）。" )
                             .arg ( flowPeerHost->text ().trimmed () )
                             .arg ( flowPeerPort->value () )
                       : QStringLiteral ( "Ping %1:%2 失败或 PIN 不匹配。" )
                             .arg ( flowPeerHost->text ().trimmed () )
                             .arg ( flowPeerPort->value () )
                );
                saveWinFlow ();
            }
        );
        connect (
            flowEdge,
            &QComboBox::currentIndexChanged,
            this,
            [ saveWinFlow ]
            {
                saveWinFlow ();
            }
        );
        connect (
            flowClip,
            &QCheckBox::toggled,
            this,
            [ saveWinFlow ]
            {
                saveWinFlow ();
            }
        );
        connect (
            flowPin,
            &QLineEdit::editingFinished,
            this,
            [ saveWinFlow ]
            {
                saveWinFlow ();
            }
        );
        connect (
            flowPeerHost,
            &QLineEdit::editingFinished,
            this,
            [ saveWinFlow ]
            {
                saveWinFlow ();
            }
        );
        winFlowLayout->addWidget ( flowCard );
        winFlowLayout->addStretch ();
        tabs->addTab ( winFlow, QStringLiteral ( "Flow" ) );
#endif
        auto* settings       = new QWidget;
        auto* settingsLayout = new QVBoxLayout ( settings );
        settingsLayout->setContentsMargins ( 0, 0, 0, 0 );
        settingsLayout->setSpacing ( 0 );
        auto* settingsScroll = new QScrollArea ( settings );
        settingsScroll->setObjectName ( QStringLiteral ( "settingsScroll" ) );
        settingsScroll->setWidgetResizable ( true );
        settingsScroll->setFrameShape ( QFrame::NoFrame );
        settingsScroll->setHorizontalScrollBarPolicy ( Qt::ScrollBarAlwaysOff );
        settingsScroll->setStyleSheet ( QStringLiteral (
            "QScrollArea#settingsScroll{background:transparent;border:0;}"
            "QScrollArea#settingsScroll > QWidget > QWidget{background:transparent;}"
            "QScrollArea#settingsScroll QScrollBar:vertical{background:transparent;width:3px;margin:8px 3px 8px 0;}"
            "QScrollArea#settingsScroll "
            "QScrollBar::handle:vertical{background:#00ead0;border-radius:1.5px;min-height:48px;}"
            "QScrollArea#settingsScroll QScrollBar::add-line:vertical,QScrollArea#settingsScroll "
            "QScrollBar::sub-line:vertical{height:0;}"
            "QScrollArea#settingsScroll QScrollBar::add-page:vertical,QScrollArea#settingsScroll "
            "QScrollBar::sub-page:vertical{background:transparent;}"
        ) );
        auto* settingsWrapper = new QWidget;
        auto* wrapperLayout   = new QHBoxLayout ( settingsWrapper );
        wrapperLayout->setContentsMargins ( 24, 26, 24, 34 );
        wrapperLayout->setSpacing ( 0 );
        wrapperLayout->addStretch ( 1 );
        auto* settingsBody = new QWidget ( settingsWrapper );
        settingsBody->setObjectName ( QStringLiteral ( "settingsBody" ) );
        settingsBody->setFixedWidth ( 520 );
        auto* bodyLayout = new QVBoxLayout ( settingsBody );
        bodyLayout->setContentsMargins ( 0, 0, 0, 0 );
        bodyLayout->setSpacing ( 10 );
        auto makeSection = [ settingsBody ] ( const QString& text, int topPad )
        {
            auto* l = new QLabel ( text, settingsBody );
            l->setStyleSheet ( QStringLiteral (
                "font-size:13px;font-weight:600;color:#b0b0b0;padding-top:%1px;background:transparent;border:0;"
            )
                    .arg ( topPad ) );
            return l;
        };
        auto makeItemTitle = [ settingsBody ] ( const QString& text )
        {
            auto* l = new QLabel ( text, settingsBody );
            l->setStyleSheet (
                QStringLiteral ( "font-size:15px;font-weight:700;color:#ffffff;background:transparent;border:0;" )
            );
            return l;
        };
        auto makeSub = [ settingsBody ] ( const QString& text )
        {
            auto* l = new QLabel ( text, settingsBody );
            l->setWordWrap ( true );
            l->setStyleSheet ( QStringLiteral ( "font-size:13px;color:#d0d0d0;background:transparent;border:0;" ) );
            return l;
        };
        auto makeLink = [ settingsBody ] ( const QString& text )
        {
            auto* b = new QPushButton ( text, settingsBody );
            b->setFlat ( true );
            b->setCursor ( Qt::PointingHandCursor );
            b->setStyleSheet ( QStringLiteral (
                "QPushButton{background:transparent;border:0;color:#00ead0;font-size:13px;font-weight:600;padding:0;"
                "text-align:left;}QPushButton:hover{color:#5ef6e5;text-decoration:underline;}"
            ) );
            return b;
        };
        bodyLayout->addWidget ( makeSection ( QStringLiteral ( "关于" ), 0 ) );
        device_->setParent ( settingsBody );
        device_->setStyleSheet (
            QStringLiteral ( "font-size:15px;font-weight:700;color:#ffffff;background:transparent;border:0;" )
        );
        bodyLayout->addWidget ( device_ );
        bodyLayout->addWidget ( makeSub ( QStringLiteral ( "您正在使用原生低占用驱动（无需安装原版 Options+）" ) ) );
        auto* checkStatus = makeLink ( QStringLiteral ( "检查状态" ) );
        checkStatus->setObjectName ( QStringLiteral ( "checkDeviceStatus" ) );
        connect (
            checkStatus,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                refreshAll ();
            }
        );
        bodyLayout->addWidget ( checkStatus, 0, Qt::AlignLeft );
        firmwareLabel_ = new QLabel ( settingsBody );
        firmwareLabel_->setObjectName ( QStringLiteral ( "firmwareLabel" ) );
        firmwareLabel_->setStyleSheet (
            QStringLiteral ( "font-size:13px;color:#b0b0b0;background:transparent;border:0;" )
        );
        firmwareLabel_->hide ();
        bodyLayout->addWidget ( firmwareLabel_ );
        auto* serialRow = new QHBoxLayout;
        serialRow->setContentsMargins ( 0, 6, 0, 0 );
        serialLabel_ = new QLabel ( QStringLiteral ( "序列号：请在设备已连接时通过控制台读取" ), settingsBody );
        serialLabel_->setStyleSheet (
            QStringLiteral ( "font-size:15px;font-weight:700;color:#ffffff;background:transparent;border:0;" )
        );
        serialLabel_->setTextInteractionFlags ( Qt::TextSelectableByMouse );
        auto* copySerial = new QPushButton ( settingsBody );
        copySerial->setIcon ( glyph ( "copy", QColor ( "#00ead0" ) ) );
        copySerial->setIconSize ( QSize ( 18, 18 ) );
        copySerial->setFixedSize ( 28, 28 );
        copySerial->setCursor ( Qt::PointingHandCursor );
        copySerial->setProperty ( "iconButton", true );
        copySerial->setToolTip ( QStringLiteral ( "复制设备信息" ) );
        connect (
            copySerial,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                QApplication::clipboard ()->setText (
                    serialLabel_->text () + QStringLiteral ( " · " ) + device_->text ()
                );
                message ( QStringLiteral ( "已复制设备信息。" ) );
            }
        );
        serialRow->addWidget ( serialLabel_ );
        serialRow->addStretch ();
        serialRow->addWidget ( copySerial );
        bodyLayout->addLayout ( serialRow );

        bodyLayout->addWidget ( makeSection ( QStringLiteral ( "支持" ), 16 ) );
        auto* supportRow = new QHBoxLayout;
        supportRow->setContentsMargins ( 0, 0, 0, 0 );
        supportRow->setSpacing ( 0 );
        supportRow->addWidget ( makeSub ( QStringLiteral ( "访问 " ) ) );
        auto* openDir = makeLink ( QStringLiteral ( "本地配置与日志目录" ) );
        openDir->setObjectName ( QStringLiteral ( "openConfigDir" ) );
        connect (
            openDir,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto dir = QFileInfo ( config_ ).absolutePath ();
                QDir ().mkpath ( dir );
                if ( runtime_ )
                    QDesktopServices::openUrl ( QUrl::fromLocalFile ( dir ) );
                message ( QStringLiteral ( "配置目录：" ) + dir );
            }
        );
        supportRow->addWidget ( openDir );
        supportRow->addWidget ( makeSub ( QStringLiteral ( " 了解更多信息。" ) ) );
        supportRow->addStretch ();
        bodyLayout->addLayout ( supportRow );

        bodyLayout->addWidget ( makeSection ( QStringLiteral ( "特性概览" ), 16 ) );
        bodyLayout->addWidget ( makeSub ( QStringLiteral ( "快速了解您的设备功能" ) ) );
        auto* startTour = makeLink ( QStringLiteral ( "启动特性概览" ) );
        startTour->setObjectName ( QStringLiteral ( "startFeatureTour" ) );
        connect (
            startTour,
            &QPushButton::clicked,
            this,
            [ tabs ]
            {
                tabs->setCurrentIndex ( 1 );
            }
        );
        bodyLayout->addWidget ( startTour, 0, Qt::AlignLeft );

        bodyLayout->addWidget ( makeSection ( QStringLiteral ( "通用" ), 16 ) );
        auto* swapToggle = new Toggle ( QStringLiteral ( "切换左/右键" ), settingsBody );
        swapToggle->setObjectName ( QStringLiteral ( "swapButtonsToggle" ) );
        {
#ifdef Q_OS_WIN
            const bool swapped =
                runtime_ ? ( ::GetSystemMetrics ( SM_SWAPBUTTON ) != 0 )
                         : ( readUiSetting ( config_, QStringLiteral ( "ui.swap_buttons" ), QStringLiteral ( "0" ) )
                               == QStringLiteral ( "1" ) );
            swapToggle->setChecked ( swapped );
#else
            swapToggle->setChecked (
                readUiSetting ( config_, QStringLiteral ( "ui.swap_buttons" ), QStringLiteral ( "0" ) )
                == QStringLiteral ( "1" )
            );
#endif
        }
        connect (
            swapToggle,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool checked )
            {
                if ( runtime_ )
                {
#ifdef Q_OS_WIN
                    ::SwapMouseButton ( checked ? TRUE : FALSE );
#endif
                    writeUiSetting (
                        config_,
                        QStringLiteral ( "ui.swap_buttons" ),
                        checked ? QStringLiteral ( "1" ) : QStringLiteral ( "0" )
                    );
                }
                message (
                    checked ? QStringLiteral ( "已切换左/右键主按钮。" )
                            : QStringLiteral ( "已恢复默认左/右键主按钮。" )
                );
            }
        );
        bodyLayout->addWidget ( swapToggle );

        autostartToggle_ = new Toggle ( QStringLiteral ( "开机自动启动（托盘模式）" ), settingsBody );
        autostartToggle_->setObjectName ( QStringLiteral ( "autostartToggle" ) );
        if ( runtime_ )
        {
#ifdef Q_OS_LINUX
            try
            {
                autostartToggle_->setChecked ( loo_linux::autostart::is_enabled () );
            }
            catch ( ... )
            {
            }
#elif defined( Q_OS_WIN )
            const QSettings runKey (
                QStringLiteral ( "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run" ),
                QSettings::NativeFormat
            );
            autostartToggle_->setChecked ( runKey.contains ( QStringLiteral ( "LogiOptionsOpen" ) ) );
#endif
        }
        bodyLayout->addWidget ( autostartToggle_ );
        connect (
            autostartToggle_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool checked )
            {
                if ( !runtime_ )
                    return;
#ifdef Q_OS_LINUX
                try
                {
                    if ( !loo_linux::autostart::set_enabled ( checked ) )
                    {
                        throw std::runtime_error ( "Cannot update autostart entry" );
                    }
                    message (
                        checked ? QStringLiteral ( "已开启开机自动启动（托盘模式）。" )
                                : QStringLiteral ( "已关闭开机自动启动。" )
                    );
                }
                catch ( const std::exception& e )
                {
                    const QSignalBlocker block ( autostartToggle_ );
                    autostartToggle_->setChecked ( !checked );
                    message ( QString::fromUtf8 ( e.what () ), true );
                }
#elif defined( Q_OS_WIN )
                QSettings runKey (
                    QStringLiteral ( "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run" ),
                    QSettings::NativeFormat
                );
                if ( checked )
                {
                    const QString cmd =
                        QStringLiteral ( "\"%1\" --tray" )
                            .arg ( QDir::toNativeSeparators ( QCoreApplication::applicationFilePath () ) );
                    runKey.setValue ( QStringLiteral ( "LogiOptionsOpen" ), cmd );
                }
                else
                {
                    runKey.remove ( QStringLiteral ( "LogiOptionsOpen" ) );
                }
                message (
                    checked ? QStringLiteral ( "已开启开机自动启动（托盘模式）。" )
                            : QStringLiteral ( "已关闭开机自动启动。" )
                );
#endif
            }
        );

        auto* logRow = new QHBoxLayout;
        logRow->setContentsMargins ( 0, 2, 0, 2 );
        auto* logLabel = new QLabel ( QStringLiteral ( "后台日志级别" ), settingsBody );
        logLabel->setStyleSheet ( QStringLiteral ( "font-size:15px;color:#eeeeee;background:transparent;border:0;" ) );
        logRow->addWidget ( logLabel );
        logRow->addStretch ();
        logLevelCombo_ = new ChoiceBox ( settingsBody );
        logLevelCombo_->setObjectName ( QStringLiteral ( "logLevelCombo" ) );
        logLevelCombo_->setFixedWidth ( 154 );
        logLevelCombo_->addItem ( QStringLiteral ( "关闭 (off)" ), QStringLiteral ( "off" ) );
        logLevelCombo_->addItem ( QStringLiteral ( "错误 (error)" ), QStringLiteral ( "error" ) );
        logLevelCombo_->addItem ( QStringLiteral ( "信息 (info)" ), QStringLiteral ( "info" ) );
        logLevelCombo_->addItem ( QStringLiteral ( "调试 (debug)" ), QStringLiteral ( "debug" ) );
        {
#ifdef Q_OS_LINUX
            const int idx = logLevelCombo_->findData ( QString::fromStdString ( prefs_.log_level ) );
#else
            const int idx = logLevelCombo_->findData (
                readUiSetting ( config_, QStringLiteral ( "ui.log_level" ), QStringLiteral ( "info" ) )
            );
#endif
            logLevelCombo_->setCurrentIndex ( idx >= 0 ? idx : 2 );
        }
        logRow->addWidget ( logLevelCombo_ );
        bodyLayout->addLayout ( logRow );
        connect (
            logLevelCombo_,
            &QComboBox::currentIndexChanged,
            this,
            [ this ]
            {
                const auto lvl = logLevelCombo_->currentData ().toString ();
#ifdef Q_OS_LINUX
                setLogLevelPreference ( lvl );
                if ( !runtime_ )
                    return;
                submit (
                    { QStringLiteral ( "log-level" ),
                        { QStringLiteral ( "log-level" ), lvl },
                        [ this, lvl ] ( bool ok, const QString&, const QString& err )
                        {
                            message ( ok ? QStringLiteral ( "后台日志级别已设为 %1。" ).arg ( lvl ) : err, !ok );
                        } }
                );
#else
                if ( runtime_ )
                    writeUiSetting ( config_, QStringLiteral ( "ui.log_level" ), lvl );
                message ( QStringLiteral ( "后台日志级别已设为 %1。" ).arg ( lvl ) );
#endif
            }
        );

        agent_ = new QLabel ( QStringLiteral ( "后台服务：状态未读取" ), settingsBody );
        agent_->setStyleSheet (
            QStringLiteral ( "color:#d0d0d0;font-size:13px;padding-top:4px;background:transparent;border:0;" )
        );
        bodyLayout->addWidget ( agent_ );
        auto* controls = new QHBoxLayout;
        controls->setSpacing ( 8 );
        start_ = new QPushButton ( QStringLiteral ( "启动后台" ), settingsBody );
        stop_  = new QPushButton ( QStringLiteral ( "停止后台" ), settingsBody );
        for ( auto* b : { start_, stop_ } )
        {
            b->setCursor ( Qt::PointingHandCursor );
            b->setStyleSheet ( QStringLiteral ( "QPushButton{padding:6px 14px;font-size:13px;border-radius:5px;}" ) );
        }
        controls->addWidget ( start_ );
        controls->addWidget ( stop_ );
        controls->addStretch ();
        bodyLayout->addLayout ( controls );

#ifdef Q_OS_LINUX
        closeToTrayToggle_ = new Toggle ( QStringLiteral ( "关闭窗口时最小化到系统托盘" ), settingsBody );
        closeToTrayToggle_->setObjectName ( QStringLiteral ( "closeToTrayToggle" ) );
        closeToTrayToggle_->setChecked ( prefs_.close_to_tray );
        bodyLayout->addWidget ( closeToTrayToggle_ );
        connect (
            closeToTrayToggle_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool checked )
            {
                prefs_.close_to_tray = checked;
                if ( checked && !enableTray ( false ) )
                {
                    message ( QStringLiteral ( "当前桌面环境无可用系统托盘；已保存偏好。" ) );
                }
                saveLinuxPrefs ();
            }
        );
        hudNotifyToggle_ =
            new Toggle ( QStringLiteral ( "桌面 HUD 通知（DPI / 滚轮 / 切换 / 低电量）" ), settingsBody );
        hudNotifyToggle_->setObjectName ( QStringLiteral ( "hudNotifyToggle" ) );
        hudNotifyToggle_->setChecked ( prefs_.hud_notifications );
        bodyLayout->addWidget ( hudNotifyToggle_ );
        connect (
            hudNotifyToggle_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool checked )
            {
                prefs_.hud_notifications = checked;
                saveLinuxPrefs ();
            }
        );
        cloudSyncGroup_ = new loo_ui::linux_panel::CloudSyncGroup (
            config_.toStdString (),
            runtime_,
            [ this ]
            {
                return confirmedSettings_;
            },
            [ this ]
            {
                return active_ || !tasks_.empty () || saveTimer_.isActive ();
            },
            [ this ] (
                const loo_linux::config_sync::Options&       opts,
                const loo_linux::config_sync::SyncResult&    res,
                std::span<const unsigned char>               localBefore,
                std::function<void ( bool, const QString& )> done
            )
            {
                applyCloudDownload ( opts, res, localBefore, std::move ( done ) );
            },
            settingsBody
        );
        bodyLayout->addWidget ( cloudSyncGroup_ );
#endif

        bodyLayout->addWidget ( makeSection ( QStringLiteral ( "其他" ), 18 ) );
        bodyLayout->addWidget ( makeItemTitle ( QStringLiteral ( "恢复默认设置" ) ) );
        bodyLayout->addWidget ( makeSub ( QStringLiteral ( "将用户设备设置恢复为默认。" ) ) );
        auto* transfers = new QHBoxLayout;
        transfers->setContentsMargins ( 0, 4, 0, 0 );
        transfers->setSpacing ( 8 );
        auto* resetDefaults = new QPushButton ( QStringLiteral ( "恢复默认设置" ), settingsBody );
        resetDefaults->setObjectName ( QStringLiteral ( "resetDefaults" ) );
        auto* exportConfig = new QPushButton ( QStringLiteral ( "导出配置" ), settingsBody );
        exportConfig->setObjectName ( QStringLiteral ( "exportConfiguration" ) );
        auto* importConfig = new QPushButton ( QStringLiteral ( "导入配置" ), settingsBody );
        importConfig->setObjectName ( QStringLiteral ( "importConfiguration" ) );
        auto* importOptionsPlus = new QPushButton ( QStringLiteral ( "导入 Options+" ), settingsBody );
        importOptionsPlus->setObjectName ( QStringLiteral ( "importOptionsPlus" ) );
        auto* advanced = new QPushButton ( QStringLiteral ( "高级配置" ), settingsBody );
        advanced->setObjectName ( QStringLiteral ( "openAdvanced" ) );
        for ( auto* b : { resetDefaults, exportConfig, importConfig, importOptionsPlus, advanced } )
        {
            b->setCursor ( Qt::PointingHandCursor );
            b->setSizePolicy ( QSizePolicy::Fixed, QSizePolicy::Fixed );
            b->setStyleSheet ( QStringLiteral ( "QPushButton{padding:6px 10px;font-size:12px;border-radius:5px;}" ) );
            transfers->addWidget ( b );
        }
        transfers->addStretch ();
        bodyLayout->addLayout ( transfers );
        bodyLayout->addStretch ();
        wrapperLayout->addWidget ( settingsBody, 0, Qt::AlignTop );
        wrapperLayout->addStretch ( 1 );
        settingsScroll->setWidget ( settingsWrapper );
        settingsLayout->addWidget ( settingsScroll, 1 );

        connect (
            resetDefaults,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( runtime_
                     && QMessageBox::question (
                            this,
                            QStringLiteral ( "恢复默认设置" ),
                            QStringLiteral ( "确定将当前映射与设备设置恢复为默认吗？" )
                        ) != QMessageBox::Yes )
                    return;
                draft_ = loo_ui::platform::fallbackConfig ();
                setEditors ( draft_ );
                scheduleSave ();
                message ( QStringLiteral ( "已恢复默认映射配置。" ) );
            }
        );
        connect (
            importOptionsPlus,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto source = QFileDialog::getOpenFileName (
                    this,
                    QStringLiteral ( "选择原版 Options+ settings.db 或 JSON" ),
                    {},
                    QStringLiteral ( "Options+ 配置 (*.db *.json);;所有文件 (*)" )
                );
                if ( source.isEmpty () )
                    return;
#ifdef Q_OS_LINUX
                importOptionsPlusFile ( source );
#else
                const auto text  = readFile ( source ).toStdString ();
                const auto macro = options_plus_import::parse_macro_json_summary ( text );
                if ( macro.valid () )
                {
                    message ( QStringLiteral ( "已解析 Options+ 宏「%1」（%2 个步骤）。" )
                            .arg ( QString::fromUtf8 ( macro.name.data (), int ( macro.name.size () ) ) )
                            .arg ( macro.cards.size () ) );
                    return;
                }
                const auto snap = options_plus_import::parse_settings_json_core ( text );
                if ( snap.found )
                {
                    message ( QStringLiteral ( "已解析 Options+ JSON（%1 个配置，%2 个宏）。" )
                            .arg ( snap.profile_count )
                            .arg ( snap.macro_count ) );
                }
                else
                {
                    message ( QStringLiteral ( "无法解析 Options+ 文件（Windows 端支持 JSON 导出文件）。" ), true );
                }
#endif
            }
        );
        connect (
            exportConfig,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto path = QFileDialog::getSaveFileName (
                    this,
                    QStringLiteral ( "导出配置" ),
                    QStringLiteral ( "LogiOptionsOpen-backup.ini" ),
                    QStringLiteral ( "配置备份 (*.ini)" )
                );
                if ( !path.isEmpty () )
                    exportConfiguration ( path );
            }
        );
        connect (
            importConfig,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto path = QFileDialog::getOpenFileName (
                    this,
                    QStringLiteral ( "导入配置" ),
                    {},
                    QStringLiteral ( "配置备份 (*.ini);;所有文件 (*)" )
                );
                if ( !path.isEmpty () )
                    importConfiguration ( path );
            }
        );
        tabs->addTab ( settings, QStringLiteral ( "设置" ) );
        auto* homePage   = new QWidget;
        auto* homeLayout = new QGridLayout ( homePage );
        homeLayout->setColumnStretch ( 0, 1 );
        homeLayout->setColumnStretch ( 2, 1 );
        homeLayout->setHorizontalSpacing ( 32 );
        auto* deviceCard = new HomeDeviceCard ( loo_ui::assetPixmap ( QStringLiteral ( "front.png" ) ), homePage );
        deviceCard->setObjectName ( "openDevice" );
        deviceCard->setText ( QStringLiteral ( "MX Master 3S" ) );
        auto* addDevice = new QPushButton ( QStringLiteral ( "添加设备" ) );
        addDevice->setObjectName ( "homeAddDevice" );
        addDevice->setIcon ( glyph ( "add" ) );
        addDevice->setIconSize ( QSize ( 22, 22 ) );
        addDevice->setMinimumSize ( 146, 42 );
        addDevice->setCursor ( Qt::PointingHandCursor );
        addDevice->setStyleSheet (
            "QPushButton{border:1px solid transparent;background:transparent;border-radius:4px;padding:0 14px 0 "
            "8px;font-size:14px;font-weight:600;color:#fbfbfb;}QPushButton:hover{background:#333333;border-color:#"
            "777777;color:#00ead0;}"
        );
        homeLayout->setRowStretch ( 0, 1 );
        homeLayout->setRowStretch ( 3, 1 );
        homeLayout->addWidget ( deviceCard, 1, 1, Qt::AlignCenter );
        header->insertWidget ( header->indexOf ( refresh ), addDevice );
        refresh->setToolTip ( refresh->text () );
        refresh->setAccessibleName ( refresh->text () );
        refresh->setText ( {} );
        refresh->setFixedSize ( 38, 38 );
        refresh->setProperty ( "iconButton", true );
        tabs->addTab ( homePage, QStringLiteral ( "首页" ) );
        connect (
            deviceCard,
            &QToolButton::clicked,
            this,
            [ tabs ]
            {
                tabs->setCurrentIndex ( 1 );
            }
        );
        connect (
            settingsShortcut,
            &QPushButton::clicked,
            this,
            [ tabs ]
            {
                tabs->setCurrentIndex ( 7 );
            }
        );
        connect (
            addDevice,
            &QPushButton::clicked,
            this,
            [ this, tabs ]
            {
                tabs->setCurrentIndex ( 5 );
#ifdef Q_OS_LINUX
                pairingPage_->refresh ();
#endif
            }
        );
        const QList<QPair<QString, int>> navigationPages{
            { QStringLiteral ( "按钮" ), 1 },
            { QStringLiteral ( "指向和滚动" ), 0 },
            { QStringLiteral ( "EASY-SWITCH" ), 5 },
            { QStringLiteral ( "FLOW" ), 6 },
            { QStringLiteral ( "设置" ), 7 }
        };
        auto* navGroup = new QButtonGroup ( this );
        navGroup->setExclusive ( true );
        for ( const auto& [ caption, index ] : navigationPages )
        {
            const QString iconName = index == 1 ? "buttons"
                                   : index == 0 ? "pointer"
                                   : index == 5 ? "easy"
                                   : index == 6 ? "flow"
                                                : "settings-bars";
            auto*         button   = new NavButton ( caption, iconName, navigationWidget );
            button->setObjectName ( QStringLiteral ( "nav%1" ).arg ( index ) );
            navGroup->addButton ( button, index );
            navigation->addWidget ( button, 0, Qt::AlignLeft );
            connect (
                button,
                &QPushButton::clicked,
                this,
                [ this, index ]
                {
                    pages_->setCurrentIndex ( index );
                }
            );
        }
        navigation->addStretch ();
        connect (
            tabs,
            &QTabWidget::currentChanged,
            this,
            [ this,
                navGroup,
                navigationWidget,
                heading,
                home,
                smart,
                ring,
                refresh,
                settingsShortcut,
                addDevice,
                homeDiv1,
                homeDiv2 ] ( int index )
            {
                smartTools_->setVisible ( index == 2 && smartStack_->currentIndex () == 0 );
                if ( auto* button = navGroup->button ( index ) )
                    button->setChecked ( true );
                addAppDrawerOpen_  = false;
                const bool editing = ( index == 0 && pointerCanvas_->selectedIndex () >= 0 )
                                  || ( index == 1 && buttonCanvas_->selectedIndex () >= 0 );
                if ( !editing && rightDrawerHost_ )
                    rightDrawerHost_->hide ();
                if ( titleBar_ )
                    titleBar_->setVisible ( !editing );
                navigationWidget->setVisible ( index != 8 && index != 2 && index != 3 && !editing );
                const auto hour = QTime::currentTime ().hour ();
                heading->setText (
                    index == 8   ? ( hour < 11     ? QStringLiteral ( "早上好" )
                                       : hour < 18 ? QStringLiteral ( "下午好" )
                                                   : QStringLiteral ( "晚上好" ) )
                    : index == 2 ? QStringLiteral ( "Smart Actions" )
                    : index == 3 ? QStringLiteral ( "Actions Ring" )
                                 : QStringLiteral ( "MX Master 3S" )
                );
                heading->setVisible ( !editing );
                home->setVisible ( index != 8 );
                smart->setVisible ( index == 8 );
                ring->setVisible ( index == 8 );
                addDevice->setVisible ( index == 8 );
                refresh->setVisible ( false );
                settingsShortcut->setVisible ( index == 8 );
                homeDiv1->setVisible ( index == 8 );
                homeDiv2->setVisible ( index == 8 );
                headerInset_->setFixedWidth ( 0 );
                rebuildProfiles ();
            }
        );
        connect (
            smart,
            &QPushButton::clicked,
            this,
            [ this, tabs ]
            {
                tabs->setCurrentIndex ( 2 );
                showSmartLibrary ();
            }
        );
        connect (
            ring,
            &QPushButton::clicked,
            this,
            [ tabs ]
            {
                tabs->setCurrentIndex ( 3 );
            }
        );
        connect (
            advanced,
            &QPushButton::clicked,
            this,
            [ tabs ]
            {
                tabs->setCurrentIndex ( 4 );
            }
        );
        connect (
            home,
            &QPushButton::clicked,
            this,
            [ this, tabs ]
            {
                if ( tabs->currentIndex () == 2 && smartStack_->currentIndex () == 1 )
                {
                    if ( smartFromButton_ )
                        tabs->setCurrentIndex ( 1 );
                    else
                        showSmartLibrary ();
                }
                else
                    tabs->setCurrentIndex ( 8 );
            }
        );
        tabs->setCurrentIndex ( 8 );
        auto* footer = new QHBoxLayout;
        battery_     = new BatteryBadge ( leftShell );
        battery_->setObjectName ( "battery" );
        footer->addWidget ( battery_ );
        footer->addSpacing ( 12 );
        status_ = new QLabel ( leftShell );
        status_->setObjectName ( QStringLiteral ( "statusMessage" ) );
        status_->setWordWrap ( false );
        status_->hide ();
        footer->addWidget ( status_ );
        footer->addStretch ();
        auto* homeBattery = new BatteryBadge ( homePage );
        homeBattery->setObjectName ( "homeBattery" );
        homeLayout->addWidget ( homeBattery, 2, 1, Qt::AlignHCenter );
        battery_->hide ();
        connect (
            tabs,
            &QTabWidget::currentChanged,
            this,
            [ this ] ( int index )
            {
                battery_->setVisible ( index != 8 && index != 2 && index != 3 );
            }
        );
        footer->addWidget ( new QSizeGrip ( central ), 0, Qt::AlignBottom );
        leftLayout->addLayout ( footer );
        setCentralWidget ( central );
        connect (
            profile_,
            &QComboBox::currentIndexChanged,
            this,
            [ this ]
            {
                if ( loading_ )
                    return;
                setEditors ( draft_ );
#ifdef Q_OS_LINUX
                notifyHud ( QStringLiteral ( "配置文件已切换" ), profile_->currentText () );
#endif
            }
        );
        setStyleSheet ( QStringLiteral (
            "QMainWindow,QWidget{background:#191919;color:#fbfbfb;font-size:15px;}"
            "QMainWindow{border:1px solid #484848;}QLabel{background:transparent;}"
            "QTabWidget::pane{border:0;}"
            "QPushButton[iconButton=true],QPushButton[headerAction=true],QPushButton#minimizeWindow,QPushButton#"
            "closeWindow{border:0;background:transparent;border-radius:4px;padding:0;}"
            "QPushButton[headerAction=true]{padding:8px 12px;}"
            "QPushButton[iconButton=true]:hover,QPushButton[headerAction=true]:hover,QPushButton#minimizeWindow:hover{"
            "background:#2c2c2c;}"
            "QPushButton#closeWindow:hover{background:#c42b1c;}"
            "QWidget#drawer,QWidget#drawer QWidget{background:#000000;}QWidget#drawer QLabel{background:transparent;}"
            "QWidget#drawer QComboBox,QWidget#drawer QSpinBox,QWidget#drawer QPushButton{background:#1d1d1d;}"
            "QWidget#drawer QPushButton[iconButton=true]{background:transparent;border:0;padding:0;}"
            "QGroupBox{border:1px solid "
            "#2e2e2e;border-radius:8px;margin-top:14px;padding:18px;}QGroupBox::title{subcontrol-origin:margin;left:"
            "12px;color:#c6c6c6;}"
            "QPushButton,QComboBox,QSpinBox,QLineEdit{background:#242424;border:1px solid "
            "#414141;border-radius:5px;padding:9px 12px;}"
            "QPushButton:hover{border-color:#00ead0;}QPushButton:disabled{color:#737c7a;}"
            "QPushButton:focus,QComboBox:focus,QSpinBox:focus,QLineEdit:focus{border-color:#00ead0;}"
            "QComboBox{padding-right:32px;border-radius:9px;}QComboBox:hover{background:#303030;border-color:#616161;}"
            "QComboBox::drop-down{width:30px;border:0;background:transparent;}QComboBox::down-arrow{image:none;}"
            "QPlainTextEdit{background:#111414;border:1px solid #333333;font-family:monospace;}"
            "QTabBar::tab{padding:12px 20px;}QTabBar::tab:selected{color:#00ead0;}"
            "QSlider::groove:horizontal{height:4px;background:#4a4a4a;border-radius:2px;}"
            "QSlider::sub-page:horizontal{background:#00ead0;border-radius:2px;}"
            "QSlider::handle:horizontal{background:#000000;border:4px solid #00ead0;width:8px;margin:-6px "
            "0;border-radius:8px;}"
            "QScrollBar:vertical{background:transparent;width:7px;margin:0;}QScrollBar::handle:vertical{background:#"
            "4a4a4a;border-radius:3px;min-height:24px;}"
            "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}QScrollBar::add-page:vertical,"
            "QScrollBar::sub-page:vertical{background:transparent;}"
            "QScrollArea#settingsScroll QScrollBar:vertical{width:4px;margin:4px 2px 4px 0;}"
            "QScrollArea#settingsScroll "
            "QScrollBar::handle:vertical{background:#00ead0;border-radius:2px;min-height:40px;}"
        ) );

        process_ = new QProcess ( this );
        loo_ui::platform::prepareProcess ( *process_ );
        processTimer_.setSingleShot ( true );
        processTimer_.setInterval ( 25000 );
        connect (
            &processTimer_,
            &QTimer::timeout,
            this,
            [ this ]
            {
                timedOut_ = true;
                process_->kill ();
            }
        );
        connect (
            process_,
            &QProcess::finished,
            this,
            [ this ] ( int code, QProcess::ExitStatus exit )
            {
                finishTask ( code == 0 && exit == QProcess::NormalExit && !timedOut_ );
            }
        );
        connect (
            process_,
            &QProcess::errorOccurred,
            this,
            [ this ] ( QProcess::ProcessError error )
            {
                if ( error == QProcess::FailedToStart )
                    finishTask ( false );
            }
        );
        saveTimer_.setSingleShot ( true );
        saveTimer_.setInterval ( 350 );
        connect (
            &saveTimer_,
            &QTimer::timeout,
            this,
            [ this ]
            {
                validateDraft ( false );
            }
        );
        connect (
            refresh,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                refreshAll ();
            }
        );
        connect (
            start_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                saveTimer_.stop ();
                validateDraft ( true );
            }
        );
        connect (
            stop_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                submit (
                    { QStringLiteral ( "stop" ),
                        { QStringLiteral ( "stop" ) },
                        [ this ] ( bool ok, const QString&, const QString& error )
                        {
                            message (
                                ok ? ( loo_ui::platform::stopConfirmsRestoration ()
                                             ? QStringLiteral ( "后台已停止并恢复标准输入。" )
                                             : QStringLiteral ( "已发送停止请求，正在核对后台状态。" ) )
                                   : error,
                                !ok
                            );
                            QTimer::singleShot (
                                700,
                                this,
                                [ this ]
                                {
                                    refreshAgent ();
                                }
                            );
                        } }
                );
            }
        );

        auto data = readFile ( config_ );
        if ( data.isEmpty () && !QFileInfo::exists ( config_ ) )
        {
            for ( const auto& path : loo_ui::platform::defaultConfigCandidates () )
            {
                data = readFile ( path );
                if ( !data.isEmpty () )
                    break;
            }
            if ( data.isEmpty () )
                data = loo_ui::platform::fallbackConfig ();
            if ( runtime_ )
            {
                if ( !QDir ().mkpath ( QFileInfo ( config_ ).absolutePath () )
                     || !writeFile ( config_, data.toUtf8 () ) )
                    message ( QStringLiteral ( "Cannot create configuration: " ) + config_, true );
            }
        }
        draft_ = data;
        setEditors ( data );
        if ( runtime_ && refreshOnOpen )
            QTimer::singleShot (
                0,
                this,
                [ this ]
                {
                    refreshAll ();
                }
            );
    }

    void applyStatus ( const QJsonObject& object )
    {
        loading_           = true;
        confirmedSettings_ = object.value ( QStringLiteral ( "settings" ) ).toObject ();
        device_->setText (
            object.value ( QStringLiteral ( "device" ) ).toString ( QStringLiteral ( "HID++ mouse" ) )
            + QStringLiteral ( "  ·  电量 " )
            + ( object.value ( QStringLiteral ( "battery" ) ).isDouble ()
                    ? QString::number ( object.value ( QStringLiteral ( "battery" ) ).toInt () ) + '%'
                    : QStringLiteral ( "未知" ) )
        );
        if ( serialLabel_ )
        {
            const auto serial = object.value ( QStringLiteral ( "serial" ) ).toString ().trimmed ();
            serialLabel_->setText (
                serial.isEmpty () ? QStringLiteral ( "序列号：请在设备已连接时通过控制台读取" )
                                  : QStringLiteral ( "序列号：%1" ).arg ( serial )
            );
        }
        if ( firmwareLabel_ )
        {
            const auto firmware = object.value ( QStringLiteral ( "firmware" ) ).toString ().trimmed ();
            firmwareLabel_->setVisible ( !firmware.isEmpty () );
            if ( !firmware.isEmpty () )
                firmwareLabel_->setText ( QStringLiteral ( "固件版本 %1" ).arg ( firmware ) );
        }
        const auto settings = object.value ( QStringLiteral ( "settings" ) ).toObject ();
        dpiChoices_.clear ();
        for ( const auto value : object.value ( QStringLiteral ( "dpi_choices" ) ).toArray () )
            dpiChoices_.push_back ( value.toInt () );
        std::sort ( dpiChoices_.begin (), dpiChoices_.end () );
        dpiChoices_.erase ( std::unique ( dpiChoices_.begin (), dpiChoices_.end () ), dpiChoices_.end () );
        if ( !dpiChoices_.empty () )
        {
            dpi_->setRange ( dpiChoices_.front (), dpiChoices_.back () );
            slider_->setRange ( 0, static_cast<int> ( dpiChoices_.size () ) - 1 );
        }
        const auto dpi = settings.value ( QStringLiteral ( "dpi" ) );
        dpi_->setVisible ( dpi.isDouble () );
        dpiUnavailable_->setVisible ( !dpi.isDouble () );
        dpi_->setEnabled ( dpi.isDouble () );
        slider_->setEnabled ( dpi.isDouble () && !dpiChoices_.empty () );
        if ( dpi.isDouble () )
        {
            dpi_->setValue ( dpi.toInt () );
            const auto found = std::find ( dpiChoices_.begin (), dpiChoices_.end (), dpi.toInt () );
            if ( found != dpiChoices_.end () )
                slider_->setValue ( static_cast<int> ( found - dpiChoices_.begin () ) );
        }
        if ( dpi.isDouble () && ( dpi.toInt () > 4000 || dpiChoices_.isEmpty () || dpiChoices_.back () < 8000 ) )
            extended_->setChecked ( true );
        syncSpeedView ();
        const auto shift = settings.value ( QStringLiteral ( "smartshift" ) );
        shiftToggle_->setEnabled ( shift.isDouble () );
        shiftToggle_->setChecked ( shift.toInt () > 0 );
        shiftControl_->setVisible ( shift.toInt () > 0 );
        if ( shift.toInt () > 0 )
            smartShift_->setValue (
                static_cast<int> ( native_smartshift::display ( shift.toInt (), savedSensitivity_ ) )
            );
        direction_->setEnabled ( settings.value ( "invert" ).isDouble () );
        if ( direction_->isEnabled () )
            ( settings.value ( "invert" ).toInt () ? inverted_ : standard_ )->setChecked ( true );
        for ( auto it = checks_.cbegin (); it != checks_.cend (); ++it )
        {
            const auto value = settings.value ( it.key () );
            it.value ()->setEnabled ( value.isDouble () );
            if ( value.isDouble () )
                it.value ()->setChecked ( value.toInt () != 0 );
        }
        thumbInvertSupported_ = settings.value ( QStringLiteral ( "thumb-invert" ) ).isDouble ();
        updateThumbInvert ();
        const auto               batVal = object.value ( QStringLiteral ( "battery" ) );
        const std::optional<int> batPct = batVal.isDouble () ? std::optional<int> ( batVal.toInt () ) : std::nullopt;
        static_cast<BatteryBadge*> ( battery_ )->setBatteryLevel ( batPct, true, true );
        static_cast<BatteryBadge*> ( findChild<QLabel*> ( "homeBattery" ) )->setBatteryLevel ( batPct, true, true );
#ifdef Q_OS_LINUX
        lastDeviceSummary_ = object.value ( QStringLiteral ( "device" ) ).toString ( QStringLiteral ( "HID++ mouse" ) );
        if ( batVal.isDouble () )
        {
            const int level = batVal.toInt ();
            lastDeviceSummary_ += QStringLiteral ( " (%1%)" ).arg ( level );
            if ( level >= 0 && level <= 15 && !lowBatteryNotified_ )
            {
                notifyHud (
                    QStringLiteral ( "鼠标低电量警告" ),
                    QStringLiteral ( "电量仅剩 %1%，请及时充电。" ).arg ( level )
                );
                lowBatteryNotified_ = true;
            }
            else if ( level > 20 )
            {
                lowBatteryNotified_ = false;
            }
        }
        updateTraySummary ();
#endif
        updatePointerSummary ();
        loading_ = false;
    }

    bool fixtureStateCorrect () const
    {
        return dpi_->value () == 1600 && shiftToggle_->isChecked ()
            && smartShift_->value () == int ( native_smartshift::percent ( 25 ) )
            && checks_.value ( QStringLiteral ( "hires" ) )->isChecked ()
            && !checks_.value ( QStringLiteral ( "thumb-invert" ) )->isEnabled ();
    }

    bool configurationBusy () const
    {
        return active_ || !tasks_.empty () || saveTimer_.isActive ();
    }
    bool exportConfiguration ( const QString& path )
    {
        if ( configurationBusy () )
        {
            message ( QStringLiteral ( "请等待当前设置保存完成。" ), true );
            return false;
        }
        if ( QFileInfo ( path ).absoluteFilePath () == QFileInfo ( config_ ).absoluteFilePath () )
        {
            message ( QStringLiteral ( "请选择与当前配置不同的备份路径。" ), true );
            return false;
        }
        try
        {
            const auto                bytes = readFile ( config_ ).toUtf8 ();
            loo_backup::Configuration backup{ std::string ( bytes.constData (), bytes.size () ) };
            for ( unsigned i = 0; i < loo_backup::names.size (); ++i )
            {
                const auto key = QString::fromLatin1 ( loo_backup::names[ i ].data (), loo_backup::names[ i ].size () );
                if ( confirmedSettings_.value ( key ).isDouble () )
                    backup.settings[ i ] = confirmedSettings_.value ( key ).toInt ();
            }
            const auto output = loo_backup::encode ( backup );
            if ( !writeFile ( path, QByteArray ( output.data (), output.size () ) ) )
                throw std::runtime_error ( "Cannot write backup" );
            message ( QStringLiteral ( "已导出全部映射及已读取的 DPI / 滚轮参数。" ) );
            return true;
        }
        catch ( const std::exception& error )
        {
            message ( QString::fromUtf8 ( error.what () ), true );
            return false;
        }
    }

    void importConfiguration ( const QString& path )
    {
        if ( configurationBusy () )
        {
            message ( QStringLiteral ( "请等待当前设置保存完成。" ), true );
            return;
        }
        try
        {
            QFile file ( path );
            if ( !file.open ( QIODevice::ReadOnly ) )
                throw std::runtime_error ( "Cannot read backup" );
            const auto bytes  = file.read ( 131073 );
            auto       backup = std::make_shared<loo_backup::Configuration> (
                loo_backup::decode ( std::string_view ( bytes.constData (), bytes.size () ) )
            );
#ifdef Q_OS_LINUX
            if ( bytes.startsWith ( "# Logi Options Open backup v1" )
                 && ( bytes.contains ( ".exe]" ) || bytes.contains ( "scroll.smooth" )
                      || bytes.contains ( "Win+Ctrl+" ) ) )
            {
                QString editor;
                for ( auto name : { "gnome-text-editor", "kate", "gedit", "mousepad", "kwrite" } )
                {
                    editor = QStandardPaths::findExecutable ( QString::fromLatin1 ( name ) );
                    if ( !editor.isEmpty () )
                        break;
                }
                backup->mappings = loo_linux::import_windows ( backup->mappings, editor.toStdString () );
            }
#endif
            const bool hasSettings = std::any_of (
                backup->settings.begin (),
                backup->settings.end (),
                [] ( auto value )
                {
                    return value.has_value ();
                }
            );
            if ( hasSettings && ( !backendRunning_ || !confirmedSettings_.value ( "dpi" ).isDouble () ) )
                throw std::runtime_error ( "Connect the mouse and start its backend before importing device settings" );
            if ( backup->settings[ 0 ] && !dpiChoices_.contains ( *backup->settings[ 0 ] ) )
                throw std::runtime_error ( "Backup DPI is unsupported by this mouse" );
            auto candidate = std::make_shared<QTemporaryFile> (
                QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/.import-XXXXXX.ini" )
            );
            if ( !candidate->open ()
                 || candidate->write ( backup->mappings.data (), backup->mappings.size () )
                        != static_cast<qint64> ( backup->mappings.size () )
                 || !candidate->flush () )
                throw std::runtime_error ( "Cannot validate backup file" );
            const auto temporary = candidate->fileName ();
            candidate->close ();
            const auto previous = readFile ( config_ );
            const auto revision = revision_;
            centralWidget ()->setEnabled ( false );
            submit (
                { QStringLiteral ( "import-validate" ),
                    { QStringLiteral ( "check-config" ), temporary },
                    [ this, backup, candidate, previous, revision ] ( bool ok, const QString&, const QString& error )
                    {
                        centralWidget ()->setEnabled ( true );
                        if ( !ok )
                        {
                            message ( QStringLiteral ( "导入失败，当前配置未修改：" ) + error, true );
                            return;
                        }
                        if ( revision != revision_ || readFile ( config_ ) != previous )
                        {
                            message ( QStringLiteral ( "配置已更改，导入已取消。" ), true );
                            return;
                        }
                        const auto& bytes = backup->mappings;
                        if ( !writeFile ( config_, QByteArray ( bytes.data (), bytes.size () ) ) )
                        {
                            message ( QStringLiteral ( "无法保存导入配置。" ), true );
                            return;
                        }
                        ++revision_;
                        draft_ = QString::fromUtf8 ( bytes.data (), bytes.size () );
                        {
                            QSignalBlocker block ( profile_ );
                            profile_->clear ();
                            profile_->addItem ( QStringLiteral ( "全局设置" ), QStringLiteral ( "global" ) );
                        }
                        setEditors ( draft_ );
                        rebuildProfiles ();
                        if ( !backendRunning_ )
                        {
                            message ( QStringLiteral ( "配置已导入；启动后台后应用。" ) );
                            return;
                        }
                        submit (
                            { QStringLiteral ( "import-reload" ),
                                { QStringLiteral ( "reload" ), config_ },
                                [ this, backup ] ( bool okay, const QString& output, const QString& failure )
                                {
                                    const auto outcome = loo_ui::platform::reloadResult (
                                        okay,
                                        QJsonDocument::fromJson ( output.toUtf8 () ).object ()
                                    );
                                    if ( outcome != loo_ui::platform::ReloadResult::Applied )
                                    {
                                        message (
                                            QStringLiteral ( "配置已保存，但后台尚未确认应用：" ) + failure,
                                            true
                                        );
                                        return;
                                    }
                                    applyImportedSettings ( backup, 0, {} );
                                } }
                        );
                    } }
            );
        }
        catch ( const std::exception& error )
        {
            message ( QStringLiteral ( "导入失败，当前配置未修改：" ) + QString::fromUtf8 ( error.what () ), true );
        }
    }

protected:
    bool eventFilter ( QObject* watched, QEvent* event ) override
    {
        if ( watched->objectName () == "titleBar" || watched->objectName () == "pageHeader" )
        {
            if ( event->type () == QEvent::MouseButtonPress )
            {
                const auto* mouse = static_cast<QMouseEvent*> ( event );
                if ( mouse->button () == Qt::LeftButton && windowHandle () )
                    return windowHandle ()->startSystemMove ();
            }
            if ( event->type () == QEvent::MouseButtonDblClick )
            {
                if ( static_cast<QMouseEvent*> ( event )->button () == Qt::LeftButton )
                {
                    isMaximized () ? showNormal () : showMaximized ();
                    return true;
                }
            }
        }
        return QMainWindow::eventFilter ( watched, event );
    }

private:
    void applyImportedSettings (
        std::shared_ptr<loo_backup::Configuration> backup,
        unsigned                                   index,
        QStringList                                failures
    )
    {
        while ( index < backup->settings.size () && !backup->settings[ index ] )
            ++index;
        if ( index == backup->settings.size () )
        {
            message (
                failures.isEmpty ()
                    ? QStringLiteral ( "配置已导入，后台已确认应用。" )
                    : QStringLiteral ( "映射已导入，以下设备参数失败：" ) + failures.join ( QStringLiteral ( "；" ) ),
                !failures.isEmpty ()
            );
            refreshAll ();
            return;
        }
        const auto key = QString::fromLatin1 ( loo_backup::names[ index ].data (), loo_backup::names[ index ].size () );
        submit (
            { QStringLiteral ( "import-setting" ),
                { QStringLiteral ( "set" ), key, QString::number ( *backup->settings[ index ] ) },
                [ this, backup, index, key, failures ] ( bool ok, const QString&, const QString& error ) mutable
                {
                    if ( !ok )
                        failures.push_back ( key + ": " + error );
                    applyImportedSettings ( backup, index + 1, std::move ( failures ) );
                } }
        );
    }
    void updatePointerSummary ()
    {
        const auto state = [ this ] ( QString key, QString on, QString off )
        {
            const auto value = confirmedSettings_.value ( key );
            return value.isDouble () ? ( value.toInt () ? on : off ) : QStringLiteral ( "未读取" );
        };
        const auto dpi = confirmedSettings_.value ( "dpi" );
        pointerCanvas_->setLabels (
            { QStringLiteral ( "滚动方向：%1\n高分辨率：%2\nSmartShift：%3" )
                    .arg (
                        state ( "invert", "反向", "标准" ),
                        state ( "hires", "开启", "关闭" ),
                        state ( "smartshift", "开启", "关闭" )
                    ),
                dpi.isDouble ()
                    ? ( extended_->isChecked ()
                              ? QStringLiteral ( "速度：%1 DPI" ).arg ( dpi.toInt () )
                              : QStringLiteral ( "速度：%1%" ).arg ( native_dpi::to_percent ( dpi.toInt (), false ) ) )
                    : QStringLiteral ( "未读取" ),
                QStringLiteral ( "速度：%1%\n滚动方向：%2" )
                    .arg ( thumbSpeed_->value () )
                    .arg (
                        confirmedSettings_.value ( "thumb-invert" ).toInt () == 1 ? QStringLiteral ( "反转" )
                                                                                  : QStringLiteral ( "默认" )
                    ) }
        );
    }
    QWidget* informationPage ( const QString& title, const QString& detail )
    {
        auto* page   = new QWidget;
        auto* layout = new QVBoxLayout ( page );
        layout->setContentsMargins ( 80, 80, 80, 80 );
        layout->addStretch ();
        auto* heading = new QLabel ( title );
        heading->setStyleSheet ( "font-size:30px;font-weight:600;" );
        layout->addWidget ( heading );
        auto* description = new QLabel ( detail );
        description->setWordWrap ( true );
        layout->addWidget ( description );
        layout->addStretch ();
        return page;
    }
    static bool isValidProfileKey ( const QString& raw )
    {
        const auto trimmed = raw.trimmed ().toLower ();
        return !trimmed.isEmpty () && trimmed != QStringLiteral ( "global" ) && !trimmed.contains ( '[' )
            && !trimmed.contains ( ']' ) && !trimmed.contains ( '\n' ) && trimmed != QStringLiteral ( "hotkeys" )
            && trimmed != QStringLiteral ( "ring" ) && !trimmed.startsWith ( QStringLiteral ( "ring/" ) );
    }
    QString effectiveTitle ( const QString& key ) const
    {
        const auto saved = savedAppTitles_.value ( key );
        if ( !saved.isEmpty () )
            return saved;
        const auto discovered = discoveredAppTitles_.value ( key );
        if ( !discovered.isEmpty () )
            return discovered;
        const auto curated = curatedAppInfo ( key );
        if ( !curated.title.isEmpty () )
            return curated.title;
        return titleCaseBaseName ( key );
    }
    QString effectiveRemark ( const QString& key ) const
    {
        const auto saved = savedAppRemarks_.value ( key );
        if ( !saved.isEmpty () )
            return saved;
        const auto discovered = discoveredAppRemarks_.value ( key );
        if ( !discovered.isEmpty () )
            return discovered;
        return curatedAppInfo ( key ).remark;
    }
    void registerDiscoveredApp (
        QMap<QString, loo_ui::platform::DiscoveredApp>& apps,
        const QString&                                  rawKey,
        const QString&                                  nameCandidate,
        const QString&                                  remarkCandidate,
        const QString&                                  path,
        bool                                            running,
        bool                                            isFriendlyName
    )
    {
        if ( !isValidProfileKey ( rawKey ) )
            return;
        const auto key = loo_ui::platform::profileName ( rawKey );
        if ( !isValidProfileKey ( key ) )
            return;
        const auto curated      = curatedAppInfo ( key );
        QString    resolvedName = sanitizeSingleLine ( nameCandidate );
        if ( resolvedName.isEmpty () )
        {
            resolvedName = !curated.title.isEmpty () ? curated.title : titleCaseBaseName ( key );
        }
        QString resolvedRemark = sanitizeSingleLine ( remarkCandidate );
        if ( !isUsefulRemark ( resolvedRemark, resolvedName ) )
            resolvedRemark.clear ();

        auto it = apps.find ( key );
        if ( it == apps.end () )
        {
            loo_ui::platform::DiscoveredApp entry;
            entry.profileKey = key;
            entry.exePath    = path;
            entry.name       = resolvedName;
            entry.remark     = resolvedRemark;
            entry.running    = running;
            apps.insert ( key, entry );
            return;
        }
        if ( running )
            it->running = true;
        if ( it->exePath.isEmpty () && !path.isEmpty () )
            it->exePath = path;
        const bool oldLooksRaw = it->name.compare ( key, Qt::CaseInsensitive ) == 0
                              || it->name.compare ( QFileInfo ( key ).completeBaseName (), Qt::CaseInsensitive ) == 0;
        if ( isFriendlyName && !resolvedName.isEmpty () && ( oldLooksRaw || it->name.isEmpty () ) )
        {
            it->name = resolvedName;
        }
        else if ( oldLooksRaw && !resolvedName.isEmpty () && resolvedName.compare ( key, Qt::CaseInsensitive ) != 0 )
        {
            it->name = resolvedName;
        }
        if ( it->remark.isEmpty () && isUsefulRemark ( resolvedRemark, it->name ) )
        {
            it->remark = resolvedRemark;
        }
    }
    void resolveWindowsExeMeta (
        const QString& exePath,
        const QString& fallbackName,
        QString&       outName,
        QString&       outRemark,
        bool&          outFriendly
    )
    {
        const QFileInfo info ( exePath );
        const auto      curated = curatedAppInfo ( info.fileName () );
        const auto      meta    = loo_ui::platform::executableMetadata ( exePath );
        if ( !fallbackName.isEmpty () )
        {
            outName     = sanitizeSingleLine ( fallbackName );
            outFriendly = true;
        }
        else if ( !curated.title.isEmpty () )
        {
            outName     = curated.title;
            outFriendly = true;
        }
        else if ( !meta.productName.isEmpty () )
        {
            outName     = sanitizeSingleLine ( meta.productName );
            outFriendly = true;
        }
        else if ( !meta.fileDescription.isEmpty () )
        {
            outName     = sanitizeSingleLine ( meta.fileDescription );
            outFriendly = true;
        }
        else
        {
            outName     = titleCaseBaseName ( info.fileName () );
            outFriendly = false;
        }
        if ( isUsefulRemark ( meta.comments, outName ) )
            outRemark = sanitizeSingleLine ( meta.comments );
        else if ( isUsefulRemark ( meta.fileDescription, outName ) )
            outRemark = sanitizeSingleLine ( meta.fileDescription );
        else if ( isUsefulRemark ( curated.remark, outName ) )
            outRemark = curated.remark;
        else
            outRemark.clear ();
    }
    void scanInstalledApps ()
    {
        QMap<QString, loo_ui::platform::DiscoveredApp> apps;
        const auto                                     running = loo_ui::platform::runningApplicationPaths ();
        for ( const auto& exePath : running )
        {
            const QFileInfo info ( exePath );
            QString         name, remark;
            bool            friendly = false;
#ifdef Q_OS_WIN
            resolveWindowsExeMeta ( exePath, {}, name, remark, friendly );
#else
            name = titleCaseBaseName ( info.fileName () );
#endif
            registerDiscoveredApp ( apps, info.fileName (), name, remark, exePath, true, friendly );
        }
        if ( !appsScanned_ )
        {
            appsScanned_ = true;
#ifdef Q_OS_WIN
            const auto shouldSkipShortcut = [] ( const QString& baseName )
            {
                const auto low = baseName.toLower ();
                return low.startsWith ( QStringLiteral ( "unins" ) )
                    || low.startsWith ( QStringLiteral ( "uninstall" ) )
                    || low.startsWith ( QStringLiteral ( "setup" ) ) || low.contains ( QStringLiteral ( "卸载" ) )
                    || low.contains ( QStringLiteral ( "帮助" ) ) || low.contains ( QStringLiteral ( "readme" ) )
                    || low.contains ( QStringLiteral ( "manual" ) );
            };
            const auto isHelperExe = [] ( const QString& fileName )
            {
                static const QSet<QString> helpers{
                    QStringLiteral ( "loo.exe" ),
                    QStringLiteral ( "logi-native.exe" ),
                    QStringLiteral ( "logi-cli.exe" ),
                    QStringLiteral ( "textinputhost.exe" ),
                    QStringLiteral ( "applicationframehost.exe" ),
                    QStringLiteral ( "shellexperiencehost.exe" ),
                    QStringLiteral ( "searchhost.exe" ),
                    QStringLiteral ( "startmenuexperiencehost.exe" ),
                    QStringLiteral ( "lockapp.exe" ),
                };
                return helpers.contains ( fileName.toLower () );
            };
            int                                         scanned       = 0;
            std::function<void ( const QString&, int )> walkShortcuts = [ & ] ( const QString& dirPath, int depth )
            {
                if ( depth > 2 || scanned >= 150 )
                    return;
                const QDir dir ( dirPath );
                if ( !dir.exists () )
                    return;
                for (
                    const auto& info :
                    dir.entryInfoList ( QStringList{ QStringLiteral ( "*.lnk" ) }, QDir::Files | QDir::Readable )
                )
                {
                    if ( scanned >= 150 )
                        return;
                    ++scanned;
                    const auto base = info.completeBaseName ().trimmed ();
                    if ( base.isEmpty () || shouldSkipShortcut ( base ) )
                        continue;
                    const auto target = info.symLinkTarget ();
                    if ( target.isEmpty () )
                        continue;
                    const QFileInfo tInfo ( target );
                    if ( !tInfo.exists ()
                         || tInfo.suffix ().compare ( QStringLiteral ( "exe" ), Qt::CaseInsensitive ) != 0 )
                        continue;
                    if ( isHelperExe ( tInfo.fileName () ) )
                        continue;
                    QString name, remark;
                    bool    friendly = true;
                    resolveWindowsExeMeta ( QDir::cleanPath ( target ), base, name, remark, friendly );
                    registerDiscoveredApp (
                        apps,
                        tInfo.fileName (),
                        name,
                        remark,
                        QDir::cleanPath ( target ),
                        false,
                        friendly
                    );
                }
                if ( depth < 2 )
                {
                    for ( const auto& sub : dir.entryInfoList ( QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable ) )
                    {
                        if ( scanned >= 150 )
                            return;
                        walkShortcuts ( sub.absoluteFilePath (), depth + 1 );
                    }
                }
            };
            for (
                const auto& root :
                { qEnvironmentVariable ( "ProgramData" ) + QStringLiteral ( "/Microsoft/Windows/Start Menu/Programs" ),
                    qEnvironmentVariable ( "APPDATA" ) + QStringLiteral ( "/Microsoft/Windows/Start Menu/Programs" ) }
            )
            {
                if ( QDir ( root ).exists () )
                    walkShortcuts ( root, 0 );
            }
            struct PopularWinApp
            {
                const char* title;
                const char* exe;
                QStringList fallbacks;
            };
            const QString              pf     = qEnvironmentVariable ( "ProgramFiles" );
            const QString              pf86   = qEnvironmentVariable ( "ProgramFiles(x86)" );
            const QString              local  = qEnvironmentVariable ( "LOCALAPPDATA" );
            const QString              winDir = qEnvironmentVariable ( "SystemRoot", QStringLiteral ( "C:/Windows" ) );
            const QList<PopularWinApp> popular{
                { "Google Chrome",
                    "chrome.exe",
                    { pf + "/Google/Chrome/Application/chrome.exe",
                        pf86 + "/Google/Chrome/Application/chrome.exe",
                        local + "/Google/Chrome/Application/chrome.exe" } },
                { "Microsoft Edge",
                    "msedge.exe",
                    { pf86 + "/Microsoft/Edge/Application/msedge.exe",
                        pf + "/Microsoft/Edge/Application/msedge.exe" } },
                { "Mozilla Firefox",
                    "firefox.exe",
                    { pf + "/Mozilla Firefox/firefox.exe", pf86 + "/Mozilla Firefox/firefox.exe" } },
                { "Visual Studio Code",
                    "code.exe",
                    { local + "/Programs/Microsoft VS Code/Code.exe", pf + "/Microsoft VS Code/Code.exe" } },
                { "WPS Office",
                    "ksolaunch.exe",
                    { local + "/Kingsoft/WPS Office/ksolaunch.exe", pf86 + "/Kingsoft/WPS Office/ksolaunch.exe" } },
                { "微信", "WeChat.exe", { pf + "/Tencent/WeChat/WeChat.exe", pf86 + "/Tencent/WeChat/WeChat.exe" } },
                { "微信", "Weixin.exe", { pf + "/Tencent/Weixin/Weixin.exe", pf86 + "/Tencent/Weixin/Weixin.exe" } },
                { "Windows 终端", "WindowsTerminal.exe", { local + "/Microsoft/WindowsApps/WindowsTerminal.exe" } },
                { "文件资源管理器", "explorer.exe", { winDir + "/explorer.exe" } },
                { "Spotify",
                    "Spotify.exe",
                    { qEnvironmentVariable ( "APPDATA" ) + "/Spotify/Spotify.exe",
                        local + "/Microsoft/WindowsApps/Spotify.exe" } },
                { "Zoom",
                    "Zoom.exe",
                    { qEnvironmentVariable ( "APPDATA" ) + "/Zoom/bin/Zoom.exe", pf + "/Zoom/bin/Zoom.exe" } },
            };
            for ( const auto& item : popular )
            {
                const auto exe  = QString::fromLatin1 ( item.exe );
                QString    path = loo_ui::platform::registeredAppPath ( exe );
                if ( path.isEmpty () )
                    path = QStandardPaths::findExecutable ( exe );
                if ( path.isEmpty () )
                {
                    for ( const auto& candidate : item.fallbacks )
                    {
                        if ( !candidate.isEmpty () && QFileInfo::exists ( candidate ) )
                        {
                            path = QDir::cleanPath ( candidate );
                            break;
                        }
                    }
                }
                if ( !path.isEmpty () )
                {
                    QString name, remark;
                    bool    friendly = true;
                    resolveWindowsExeMeta ( path, QString::fromUtf8 ( item.title ), name, remark, friendly );
                    registerDiscoveredApp ( apps, exe, name, remark, path, false, friendly );
                }
            }
#else
            int scanned = 0;
            for ( const auto& dirPath : QStandardPaths::standardLocations ( QStandardPaths::ApplicationsLocation ) )
            {
                if ( scanned >= 150 )
                    break;
                const QDir dir ( dirPath );
                if ( !dir.exists () )
                    continue;
                for (
                    const auto& info :
                    dir.entryInfoList ( QStringList{ QStringLiteral ( "*.desktop" ) }, QDir::Files | QDir::Readable )
                )
                {
                    if ( scanned >= 150 )
                        break;
                    ++scanned;
                    const auto content = readFile ( info.absoluteFilePath () );
                    bool       inEntry = false, hidden = false;
                    QString    name, nameZh, comment, commentZh, generic, genericZh, icon, wmClass, exec;
                    for ( const auto& rawLine : content.split ( '\n' ) )
                    {
                        const auto line = rawLine.trimmed ();
                        if ( line.startsWith ( '[' ) )
                        {
                            inEntry = ( line == QStringLiteral ( "[Desktop Entry]" ) );
                            continue;
                        }
                        if ( !inEntry || line.startsWith ( '#' ) )
                            continue;
                        const int eq = line.indexOf ( '=' );
                        if ( eq <= 0 )
                            continue;
                        const auto k = line.left ( eq ).trimmed ();
                        const auto v = line.mid ( eq + 1 ).trimmed ();
                        if ( k == QStringLiteral ( "NoDisplay" ) || k == QStringLiteral ( "Hidden" ) )
                        {
                            if ( v.compare ( QStringLiteral ( "true" ), Qt::CaseInsensitive ) == 0 )
                                hidden = true;
                        }
                        else if ( k == QStringLiteral ( "Name[zh_CN]" ) )
                            nameZh = v;
                        else if ( k == QStringLiteral ( "Name" ) )
                            name = v;
                        else if ( k == QStringLiteral ( "Comment[zh_CN]" ) )
                            commentZh = v;
                        else if ( k == QStringLiteral ( "Comment" ) )
                            comment = v;
                        else if ( k == QStringLiteral ( "GenericName[zh_CN]" ) )
                            genericZh = v;
                        else if ( k == QStringLiteral ( "GenericName" ) )
                            generic = v;
                        else if ( k == QStringLiteral ( "Icon" ) )
                            icon = v;
                        else if ( k == QStringLiteral ( "StartupWMClass" ) )
                            wmClass = v;
                        else if ( k == QStringLiteral ( "Exec" ) )
                            exec = v;
                    }
                    if ( hidden )
                        continue;
                    QString key = wmClass.trimmed ();
                    if ( key.isEmpty () && !exec.isEmpty () )
                    {
                        auto token = exec.trimmed ();
                        if ( token.startsWith ( '"' ) )
                        {
                            const int end = token.indexOf ( '"', 1 );
                            token         = end > 1 ? token.mid ( 1, end - 1 ) : token.mid ( 1 );
                        }
                        else
                        {
                            token = token.section ( ' ', 0, 0 );
                        }
                        token.replace ( '\\', '/' );
                        key = QFileInfo ( token ).completeBaseName ();
                    }
                    const QString display = !nameZh.isEmpty () ? nameZh
                                          : !name.isEmpty ()   ? name
                                                               : titleCaseBaseName ( key );
                    QString       remark;
                    for ( const auto& candidate : { commentZh, comment, genericZh, generic } )
                    {
                        if ( isUsefulRemark ( candidate, display ) )
                        {
                            remark = sanitizeSingleLine ( candidate );
                            break;
                        }
                    }
                    if ( remark.isEmpty () )
                        remark = curatedAppInfo ( key ).remark;
                    if ( !key.isEmpty () )
                        registerDiscoveredApp ( apps, key, display, remark, icon, false, true );
                }
            }
#endif
        }
        // Cache previously discovered entries across re-opens, keeping running status upgraded.
        for ( auto it = discoveredAppTitles_.cbegin (); it != discoveredAppTitles_.cend (); ++it )
        {
            const auto path = discoveredAppPaths_.value ( it.key () );
            registerDiscoveredApp (
                apps,
                it.key (),
                it.value (),
                discoveredAppRemarks_.value ( it.key () ),
                path,
                false,
                true
            );
        }
        // Guaranteed fallback catalog so minimal CI environments still expose common browsers/editors.
        for (
            const auto& key : QStringList{
                QStringLiteral ( "firefox" ),
                QStringLiteral ( "chrome" ),
                QStringLiteral ( "msedge" ),
                QStringLiteral ( "code" ),
                QStringLiteral ( "wps" )
            }
        )
        {
            const auto norm    = loo_ui::platform::profileName ( key );
            const auto curated = curatedAppInfo ( key );
            if ( !apps.contains ( norm ) )
                registerDiscoveredApp ( apps, norm, curated.title, curated.remark, {}, false, true );
        }
        discoveredAppPaths_.clear ();
        discoveredAppTitles_.clear ();
        discoveredAppRemarks_.clear ();
        for ( auto it = apps.cbegin (); it != apps.cend (); ++it )
        {
            discoveredAppTitles_.insert ( it.key (), it->name );
            if ( !it->remark.isEmpty () )
                discoveredAppRemarks_.insert ( it.key (), it->remark );
            if ( !it->exePath.isEmpty () )
                discoveredAppPaths_.insert ( it.key (), it->exePath );
        }
        cachedApps_ = apps.values ();
        std::ranges::sort (
            cachedApps_,
            [] ( const loo_ui::platform::DiscoveredApp& a, const loo_ui::platform::DiscoveredApp& b )
            {
                if ( a.running != b.running )
                    return a.running && !b.running;
                const bool aHasPath = !a.exePath.isEmpty ();
                const bool bHasPath = !b.exePath.isEmpty ();
                if ( aHasPath != bHasPath )
                    return aHasPath && !bHasPath;
                return a.name.compare ( b.name, Qt::CaseInsensitive ) < 0;
            }
        );
    }
    void populateAppPicker ()
    {
        if ( !appPickerList_ )
            return;
        scanInstalledApps ();
        appPickerList_->clear ();
        for ( const auto& app : cachedApps_ )
        {
            const bool    added         = profile_->findData ( app.profileKey ) >= 0;
            const QString displayName   = effectiveTitle ( app.profileKey );
            const QString displayRemark = effectiveRemark ( app.profileKey );
            const QString badge =
                added ? QStringLiteral ( "已添加" ) : ( app.running ? QStringLiteral ( "正在运行" ) : QString{} );
            auto* item =
                new QListWidgetItem ( applicationIcon ( app.profileKey, app.exePath ), displayName, appPickerList_ );
            item->setData ( Qt::UserRole, app.profileKey );
            item->setData ( Qt::UserRole + 1, displayRemark );
            item->setData ( Qt::UserRole + 2, badge );
            item->setToolTip (
                displayRemark.isEmpty () ? displayName : ( displayName + QStringLiteral ( "\n" ) + displayRemark )
            );
        }
        filterAppPicker ( profileName_ ? profileName_->text () : QString{} );
    }
    void filterAppPicker ( const QString& query )
    {
        if ( !appPickerList_ )
            return;
        const auto q            = query.trimmed ();
        const auto queryKey     = loo_ui::platform::profileName ( q );
        int        exactMatch   = -1;
        int        firstVisible = -1;
        for ( int i = 0; i < appPickerList_->count (); ++i )
        {
            auto*      item   = appPickerList_->item ( i );
            const auto key    = item->data ( Qt::UserRole ).toString ();
            const auto name   = item->data ( Qt::DisplayRole ).toString ();
            const auto remark = item->data ( Qt::UserRole + 1 ).toString ();
            const bool match  = q.isEmpty () || name.contains ( q, Qt::CaseInsensitive )
                             || remark.contains ( q, Qt::CaseInsensitive ) || key.contains ( q, Qt::CaseInsensitive );
            item->setHidden ( !match );
            if ( match && key == queryKey )
                exactMatch = i;
            if ( match && firstVisible < 0 )
                firstVisible = i;
        }
        appPickerList_->setCurrentRow ( exactMatch >= 0 ? exactMatch : firstVisible );
    }
    void commitProfile ( const QString& rawKey, const QString& explicitTitle = {}, const QString& explicitNote = {} )
    {
        if ( !isValidProfileKey ( rawKey ) )
            return;
        const auto name = loo_ui::platform::profileName ( rawKey );
        if ( !isValidProfileKey ( name ) )
            return;
        const QString title =
            sanitizeSingleLine ( !explicitTitle.isEmpty () ? explicitTitle : effectiveTitle ( name ) );
        QString note;
        if ( profileNote_ && !profileNote_->text ().trimmed ().isEmpty () )
        {
            note = sanitizeSingleLine ( profileNote_->text () );
        }
        else if ( !explicitNote.isEmpty () )
        {
            note = sanitizeSingleLine ( explicitNote );
        }
        else
        {
            note = sanitizeSingleLine ( effectiveRemark ( name ) );
        }
        draft_ = setSectionMeta ( draft_, name, title, note );
        savedAppTitles_.insert ( name, title );
        if ( !note.isEmpty () )
            savedAppRemarks_.insert ( name, note );
        else
            savedAppRemarks_.remove ( name );
        int index = profile_->findData ( name );
        if ( index < 0 )
        {
            const QSignalBlocker block ( profile_ );
            profile_->addItem ( title, name );
            index = profile_->count () - 1;
        }
        else
        {
            profile_->setItemText ( index, title );
        }
        profile_->setCurrentIndex ( index );
        if ( profileName_ )
            profileName_->clear ();
        if ( profileNote_ )
        {
            const QSignalBlocker b ( profileNote_ );
            profileNote_->clear ();
        }
        closeAddAppDrawer ();
        if ( pages_ && pages_->currentIndex () == 0 )
            pages_->setCurrentIndex ( 1 );
        setEditors ( draft_ );
        scheduleSave ( true );
    }
    void openEditProfileMetaDialog ( int index, const QString& key )
    {
        QDialog dialog ( this );
        dialog.setWindowTitle ( QStringLiteral ( "编辑名称与备注" ) );
        dialog.setMinimumWidth ( 360 );
        dialog.setStyleSheet ( QStringLiteral (
            "QDialog{background:#141414;color:#fbfbfb;}"
            "QLabel{background:transparent;color:#d0d0d0;font-size:13px;}"
            "QLineEdit{background:#1c1c1c;border:1px solid #3a3a3a;border-radius:6px;padding:8px "
            "10px;color:#fbfbfb;font-size:14px;}"
            "QLineEdit:focus{border-color:#00ead0;}"
        ) );
        auto* layout = new QVBoxLayout ( &dialog );
        layout->setContentsMargins ( 20, 18, 20, 18 );
        layout->setSpacing ( 10 );
        layout->addWidget ( new QLabel ( QStringLiteral ( "名称" ), &dialog ) );
        auto* titleEdit = new QLineEdit ( effectiveTitle ( key ), &dialog );
        titleEdit->setPlaceholderText ( titleCaseBaseName ( key ) );
        layout->addWidget ( titleEdit );
        layout->addWidget ( new QLabel ( QStringLiteral ( "备注（可选）" ), &dialog ) );
        auto* noteEdit = new QLineEdit ( effectiveRemark ( key ), &dialog );
        noteEdit->setPlaceholderText ( QStringLiteral ( "例如：网页浏览器 · 拇指滚轮切换标签页" ) );
        layout->addWidget ( noteEdit );
        auto* buttons = new QHBoxLayout;
        buttons->addStretch ();
        auto* cancel = new QPushButton ( QStringLiteral ( "取消" ), &dialog );
        cancel->setCursor ( Qt::PointingHandCursor );
        cancel->setStyleSheet ( QStringLiteral (
            "QPushButton{background:#242424;border:1px solid #3a3a3a;border-radius:6px;padding:7px "
            "16px;color:#fbfbfb;}QPushButton:hover{border-color:#666;}"
        ) );
        auto* save = new QPushButton ( QStringLiteral ( "保存" ), &dialog );
        save->setCursor ( Qt::PointingHandCursor );
        save->setDefault ( true );
        save->setStyleSheet ( QStringLiteral (
            "QPushButton{background:#00ead0;border:0;border-radius:6px;padding:7px "
            "18px;color:#000000;font-weight:600;}QPushButton:hover{background:#03dbc3;}"
        ) );
        buttons->addWidget ( cancel );
        buttons->addWidget ( save );
        layout->addSpacing ( 4 );
        layout->addLayout ( buttons );
        connect ( cancel, &QPushButton::clicked, &dialog, &QDialog::reject );
        connect ( save, &QPushButton::clicked, &dialog, &QDialog::accept );
        if ( dialog.exec () != QDialog::Accepted )
            return;
        const QString newTitle = sanitizeSingleLine ( titleEdit->text () ).isEmpty ()
                                   ? titleCaseBaseName ( key )
                                   : sanitizeSingleLine ( titleEdit->text () );
        const QString newNote  = sanitizeSingleLine ( noteEdit->text () );
        draft_                 = setSectionMeta ( draft_, key, newTitle, newNote );
        if ( index >= 0 && index < profile_->count () )
            profile_->setItemText ( index, newTitle );
        setEditors ( draft_ );
        scheduleSave ( true );
    }
    void openAddAppDrawer ()
    {
        if ( addAppDrawerOpen_ )
        {
            closeAddAppDrawer ();
            return;
        }
        if ( pointerCanvas_ )
            pointerCanvas_->setSelected ( -1 );
        if ( buttonCanvas_ )
            buttonCanvas_->setSelected ( -1 );
        populateAppPicker ();
        if ( profileName_ )
            profileName_->clear ();
        if ( profileNote_ )
        {
            const QSignalBlocker b ( profileNote_ );
            profileNote_->clear ();
        }
        addAppDrawerOpen_ = true;
        if ( navigation_ )
            navigation_->hide ();
        if ( heading_ )
            heading_->hide ();
        if ( titleBar_ )
            titleBar_->hide ();
        headerInset_->setFixedWidth ( 0 );
        rightDrawerStack_->setCurrentWidget ( addAppDrawer_ );
        rightDrawerHost_->setFixedWidth ( drawerWidth () );
        rightDrawerHost_->show ();
        Reveal::enter ( rightDrawerHost_, { 36, 0 } );
        if ( profileName_ )
            profileName_->setFocus ();
    }
    void closeAddAppDrawer ()
    {
        addAppDrawerOpen_ = false;
        if ( rightDrawerHost_ )
            rightDrawerHost_->hide ();
        if ( titleBar_ )
            titleBar_->show ();
        if ( navigation_ && pages_ )
        {
            const int idx = pages_->currentIndex ();
            navigation_->setVisible ( idx != 8 && idx != 2 && idx != 3 );
        }
        if ( heading_ )
            heading_->show ();
        if ( headerInset_ )
            headerInset_->setFixedWidth ( 0 );
    }
    QWidget* buildAddAppDrawer ()
    {
        auto* drawer = new QWidget;
        drawer->setObjectName ( QStringLiteral ( "drawer" ) );
        auto* outer = new QVBoxLayout ( drawer );
        outer->setContentsMargins ( 0, 0, 0, 0 );
        outer->setSpacing ( 0 );
        auto* drawerHead = new QWidget ( drawer );
        drawerHead->setObjectName ( QStringLiteral ( "drawerHead" ) );
        drawerHead->setStyleSheet (
            QStringLiteral ( "QWidget#drawerHead{background:#141414;border-bottom:1px solid #242424;}" )
        );
        auto* top = new QHBoxLayout ( drawerHead );
        top->setContentsMargins ( 24, 18, 20, 16 );
        auto* title = new QLabel ( QStringLiteral ( "添加应用程序" ), drawerHead );
        title->setStyleSheet ( QStringLiteral ( "font-size:22px;font-weight:700;background:transparent;border:0;" ) );
        top->addWidget ( title );
        top->addStretch ();
        auto* close = new QPushButton ( drawerHead );
        close->setIcon ( glyph ( "close" ) );
        close->setIconSize ( QSize ( 24, 24 ) );
        close->setProperty ( "iconButton", true );
        close->setObjectName ( QStringLiteral ( "closeAddAppDrawer" ) );
        close->setAccessibleName ( QStringLiteral ( "关闭侧栏" ) );
        close->setFixedSize ( 36, 36 );
        top->addWidget ( close );
        outer->addWidget ( drawerHead );
        connect (
            close,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                closeAddAppDrawer ();
            }
        );

        auto* content = new QVBoxLayout;
        content->setContentsMargins ( 24, 18, 24, 20 );
        content->setSpacing ( 12 );
        outer->addLayout ( content, 1 );

        auto* subtitle = new QLabel ( QStringLiteral ( "为特定应用程序定制专属按钮和滚轮操作。" ), drawer );
        subtitle->setWordWrap ( true );
        subtitle->setStyleSheet ( QStringLiteral ( "font-size:13px;color:#b5b5b5;background:transparent;border:0;" ) );
        content->addWidget ( subtitle );

        profileName_ = new QLineEdit ( drawer );
        profileName_->setObjectName ( QStringLiteral ( "profileName" ) );
        profileName_->setPlaceholderText ( QStringLiteral ( "搜索应用程序" ) );
        profileName_->setClearButtonEnabled ( true );
        profileName_->setStyleSheet ( QStringLiteral (
            "QLineEdit{background:#181818;border:1px solid #333333;border-radius:6px;padding:9px "
            "12px;font-size:14px;color:#fbfbfb;}"
            "QLineEdit:focus{border-color:#00ead0;}"
        ) );
        content->addWidget ( profileName_ );

        auto* section = new QLabel ( QStringLiteral ( "已安装的应用程序" ), drawer );
        section->setStyleSheet ( QStringLiteral (
            "font-size:13px;font-weight:600;color:#9a9a9a;background:transparent;border:0;padding-top:4px;"
        ) );
        content->addWidget ( section );

        appPickerList_ = new QListWidget ( drawer );
        appPickerList_->setObjectName ( QStringLiteral ( "appPickerList" ) );
        appPickerList_->setIconSize ( QSize ( 28, 28 ) );
        appPickerList_->setFrameShape ( QFrame::NoFrame );
        appPickerList_->setMouseTracking ( true );
        appPickerList_->setItemDelegate ( new AppPickerDelegate ( appPickerList_ ) );
        appPickerList_->setHorizontalScrollBarPolicy ( Qt::ScrollBarAlwaysOff );
        appPickerList_->setVerticalScrollMode ( QAbstractItemView::ScrollPerPixel );
        appPickerList_->setStyleSheet ( QStringLiteral (
            "QListWidget{background:#000000;border:0;outline:0;}"
            "QScrollBar:vertical{background:transparent;width:4px;margin:2px 0;}"
            "QScrollBar::handle:vertical{background:#4a4a4a;border-radius:2px;min-height:32px;}"
            "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
            "QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}"
        ) );
        content->addWidget ( appPickerList_, 1 );

        profileNote_ = new QLineEdit ( drawer );
        profileNote_->setObjectName ( QStringLiteral ( "profileNote" ) );
        profileNote_->setPlaceholderText ( QStringLiteral ( "备注（可选）" ) );
        profileNote_->setClearButtonEnabled ( true );
        profileNote_->setStyleSheet ( QStringLiteral (
            "QLineEdit{background:#181818;border:1px solid #333333;border-radius:6px;padding:8px "
            "12px;font-size:13px;color:#fbfbfb;}"
            "QLineEdit:focus{border-color:#00ead0;}"
        ) );
        content->addWidget ( profileNote_ );

        auto* actions = new QHBoxLayout;
        actions->setSpacing ( 10 );
        auto* browseOtherApp = new QPushButton ( QStringLiteral ( "添加其他应用程序…" ), drawer );
        browseOtherApp->setObjectName ( QStringLiteral ( "browseOtherApp" ) );
        browseOtherApp->setCursor ( Qt::PointingHandCursor );
        browseOtherApp->setStyleSheet ( QStringLiteral (
            "QPushButton{background:#1d1d1d;border:1px solid #3a3a3a;border-radius:6px;padding:9px "
            "14px;font-size:13px;color:#fbfbfb;}"
            "QPushButton:hover{border-color:#00ead0;color:#00ead0;}"
        ) );
        auto* addProfile = new QPushButton ( QStringLiteral ( "添加" ), drawer );
        addProfile->setObjectName ( QStringLiteral ( "addProfile" ) );
        addProfile->setCursor ( Qt::PointingHandCursor );
        addProfile->setStyleSheet ( QStringLiteral (
            "QPushButton{background:#00ead0;color:#000000;border:0;border-radius:6px;padding:9px "
            "22px;font-weight:600;font-size:13px;}"
            "QPushButton:hover{background:#03dbc3;}"
        ) );
        actions->addWidget ( browseOtherApp, 1 );
        actions->addWidget ( addProfile );
        content->addLayout ( actions );

        connect (
            profileName_,
            &QLineEdit::textChanged,
            this,
            [ this ] ( const QString& text )
            {
                filterAppPicker ( text );
            }
        );
        connect ( profileName_, &QLineEdit::returnPressed, addProfile, &QPushButton::click );
        connect (
            appPickerList_,
            &QListWidget::currentItemChanged,
            this,
            [ this ] ( QListWidgetItem* current, QListWidgetItem* )
            {
                if ( !profileNote_ )
                    return;
                const QSignalBlocker block ( profileNote_ );
                profileNote_->setText (
                    current ? savedAppRemarks_.value ( current->data ( Qt::UserRole ).toString () ) : QString{}
                );
            }
        );
        connect (
            appPickerList_,
            &QListWidget::itemClicked,
            this,
            [ this ] ( QListWidgetItem* item )
            {
                if ( !item )
                    return;
                commitProfile ( item->data ( Qt::UserRole ).toString () );
            }
        );
        connect (
            browseOtherApp,
            &QPushButton::clicked,
            this,
            [ this ]
            {
#ifdef Q_OS_WIN
                const auto selected = QFileDialog::getOpenFileName (
                    this,
                    QStringLiteral ( "选择应用程序" ),
                    {},
                    QStringLiteral ( "Windows 应用程序 (*.exe);;所有文件 (*)" )
                );
#else
                const auto selected = QFileDialog::getOpenFileName (
                    this,
                    QStringLiteral ( "选择应用程序" ),
                    QStringLiteral ( "/usr/share/applications" ),
                    QStringLiteral ( "应用程序 (*.desktop *);;所有文件 (*)" )
                );
#endif
                if ( selected.isEmpty () )
                    return;
                const QFileInfo info ( selected );
                QString         key     = info.fileName ();
                QString         display = titleCaseBaseName ( info.fileName () );
                QString         remark;
                QString         iconOrPath = selected;
#ifdef Q_OS_WIN
                bool friendly = false;
                resolveWindowsExeMeta ( selected, {}, display, remark, friendly );
#else
                if ( info.suffix ().compare ( QStringLiteral ( "desktop" ), Qt::CaseInsensitive ) == 0 )
                {
                    const auto content = readFile ( selected );
                    bool       inEntry = false;
                    QString    name, nameZh, comment, commentZh, generic, genericZh, icon, wmClass, exec;
                    for ( const auto& rawLine : content.split ( '\n' ) )
                    {
                        const auto line = rawLine.trimmed ();
                        if ( line.startsWith ( '[' ) )
                        {
                            inEntry = ( line == QStringLiteral ( "[Desktop Entry]" ) );
                            continue;
                        }
                        if ( !inEntry || line.startsWith ( '#' ) )
                            continue;
                        const int eq = line.indexOf ( '=' );
                        if ( eq <= 0 )
                            continue;
                        const auto k = line.left ( eq ).trimmed ();
                        const auto v = line.mid ( eq + 1 ).trimmed ();
                        if ( k == QStringLiteral ( "Name[zh_CN]" ) )
                            nameZh = v;
                        else if ( k == QStringLiteral ( "Name" ) )
                            name = v;
                        else if ( k == QStringLiteral ( "Comment[zh_CN]" ) )
                            commentZh = v;
                        else if ( k == QStringLiteral ( "Comment" ) )
                            comment = v;
                        else if ( k == QStringLiteral ( "GenericName[zh_CN]" ) )
                            genericZh = v;
                        else if ( k == QStringLiteral ( "GenericName" ) )
                            generic = v;
                        else if ( k == QStringLiteral ( "Icon" ) )
                            icon = v;
                        else if ( k == QStringLiteral ( "StartupWMClass" ) )
                            wmClass = v;
                        else if ( k == QStringLiteral ( "Exec" ) )
                            exec = v;
                    }
                    if ( !wmClass.isEmpty () )
                        key = wmClass;
                    else if ( !exec.isEmpty () )
                    {
                        auto token = exec.trimmed ();
                        if ( token.startsWith ( '"' ) )
                        {
                            const int end = token.indexOf ( '"', 1 );
                            token         = end > 1 ? token.mid ( 1, end - 1 ) : token.mid ( 1 );
                        }
                        else
                            token = token.section ( ' ', 0, 0 );
                        token.replace ( '\\', '/' );
                        key = QFileInfo ( token ).completeBaseName ();
                    }
                    display = !nameZh.isEmpty () ? nameZh : !name.isEmpty () ? name : titleCaseBaseName ( key );
                    for ( const auto& candidate : { commentZh, comment, genericZh, generic } )
                    {
                        if ( isUsefulRemark ( candidate, display ) )
                        {
                            remark = sanitizeSingleLine ( candidate );
                            break;
                        }
                    }
                    if ( !icon.isEmpty () )
                        iconOrPath = icon;
                }
#endif
                const auto norm = loo_ui::platform::profileName ( key );
                if ( !isValidProfileKey ( norm ) )
                    return;
                discoveredAppTitles_.insert ( norm, display.isEmpty () ? titleCaseBaseName ( norm ) : display );
                if ( !remark.isEmpty () )
                    discoveredAppRemarks_.insert ( norm, remark );
                if ( !iconOrPath.isEmpty () )
                    discoveredAppPaths_.insert ( norm, iconOrPath );
                commitProfile ( norm, display, remark );
            }
        );
        connect (
            addProfile,
            &QPushButton::clicked,
            this,
            [ this, browseOtherApp ]
            {
                if ( auto* current = appPickerList_->currentItem (); current && !current->isHidden () )
                {
                    commitProfile ( current->data ( Qt::UserRole ).toString () );
                    return;
                }
                const auto raw = profileName_->text ().trimmed ();
                if ( isValidProfileKey ( raw ) )
                {
                    commitProfile ( raw );
                    return;
                }
                browseOtherApp->click ();
            }
        );
        return drawer;
    }
    void rebuildProfiles ()
    {
        if ( !profileBar_ )
            return;
        QStringList signature{
            QString::number ( pages_->currentIndex () ),
            QString::number ( profile_->currentIndex () ),
            QString::number ( width () >= 1100 ),
            QString::number ( smartStack_ ? smartStack_->currentIndex () : -1 )
        };
        for ( int i = 0; i < profile_->count (); ++i )
        {
            const auto k = profile_->itemData ( i ).toString ();
            signature.append ( k );
            signature.append ( savedAppTitles_.value ( k ) );
            signature.append ( savedAppRemarks_.value ( k ) );
        }
        if ( profileSignature_ == signature )
            return;
        profileSignature_ = signature;
        while ( auto* item = profileBar_->takeAt ( 0 ) )
        {
            if ( auto* widget = item->widget () )
            {
                widget->hide ();
                widget->deleteLater ();
            }
            delete item;
        }
        profileBar_->addStretch ();
        const bool visible = pages_ && ( pages_->currentIndex () == 0 || pages_->currentIndex () == 1 );
        profileHost_->setVisible ( visible );
        if ( !visible )
            return;
        const int     count       = profile_->count ();
        constexpr int visibleApps = 5;
        const int     selectedApp = profile_->currentIndex ();
        const int     first = std::clamp ( selectedApp - visibleApps / 2, 1, std::max ( 1, count - visibleApps ) );
        for ( int i = 0; i < count; ++i )
        {
            if ( i > 0 && ( i < first || i >= first + visibleApps ) )
                continue;
            const auto name   = profile_->itemData ( i ).toString ();
            auto*      button = new QPushButton;
            button->setObjectName ( QStringLiteral ( "profile_%1" ).arg ( name ) );
            button->setFixedSize ( 48, 48 );
            QString tip;
            if ( name == "global" )
            {
                tip = QStringLiteral ( "全局设置" );
            }
            else
            {
                const auto displayName   = effectiveTitle ( name );
                const auto displayRemark = effectiveRemark ( name );
                tip =
                    displayRemark.isEmpty () ? displayName : ( displayName + QStringLiteral ( "\n" ) + displayRemark );
            }
            button->setToolTip ( tip );
            button->setAccessibleName ( name == "global" ? QStringLiteral ( "全局设置" ) : effectiveTitle ( name ) );
            button->setIcon (
                name == "global" ? glyph ( "global" ) : applicationIcon ( name, discoveredAppPaths_.value ( name ) )
            );
            button->setIconSize ( QSize ( 30, 30 ) );
            const bool selected = ( i == profile_->currentIndex () );
            if ( name == "global" && selected )
                button->setIcon ( glyph ( "global", QColor ( "#00cbbd" ) ) );
            button->setStyleSheet ( QStringLiteral (
                "QPushButton{border:0;border-radius:0;background:transparent;padding:6px 8px 8px;border-bottom:3px "
                "solid %1;}QPushButton:hover{background:#242424;}"
            )
                    .arg ( selected ? "#00cbbd" : "transparent" ) );
            connect (
                button,
                &QPushButton::clicked,
                this,
                [ this, i ]
                {
                    profile_->setCurrentIndex ( i );
                    if ( i > 0 && pages_->currentIndex () == 0 )
                        pages_->setCurrentIndex ( 1 );
                    rebuildProfiles ();
                }
            );
            if ( i > 0 )
            {
                button->setContextMenuPolicy ( Qt::CustomContextMenu );
                connect (
                    button,
                    &QWidget::customContextMenuRequested,
                    this,
                    [ this, button, i, name ] ( const QPoint& pos )
                    {
                        QMenu menu ( button );
                        auto* editAction   = menu.addAction ( QStringLiteral ( "编辑名称与备注…" ) );
                        auto* removeAction = menu.addAction ( QStringLiteral ( "移除此应用程序配置" ) );
                        auto* chosen       = menu.exec ( button->mapToGlobal ( pos ) );
                        if ( chosen == editAction )
                        {
                            openEditProfileMetaDialog ( i, name );
                        }
                        else if ( chosen == removeAction )
                        {
                            draft_ = removeConfigSection ( draft_, name );
                            savedAppTitles_.remove ( name );
                            savedAppRemarks_.remove ( name );
                            {
                                const QSignalBlocker block ( profile_ );
                                profile_->removeItem ( i );
                                profile_->setCurrentIndex ( 0 );
                            }
                            setEditors ( draft_ );
                            scheduleSave ( true );
                        }
                    }
                );
            }
            profileBar_->addWidget ( button );
        }
        if ( count > visibleApps + 1 )
        {
            auto* more = new QToolButton;
            more->setText ( QStringLiteral ( "…" ) );
            more->setAccessibleName ( QStringLiteral ( "全部应用" ) );
            more->setPopupMode ( QToolButton::InstantPopup );
            auto* menu = new QMenu ( more );
            for ( int i = 1; i < count; ++i )
            {
                const auto name          = profile_->itemData ( i ).toString ();
                const auto displayName   = effectiveTitle ( name );
                const auto displayRemark = effectiveRemark ( name );
                const auto entryText =
                    displayRemark.isEmpty () ? displayName : ( displayName + QStringLiteral ( " — " ) + displayRemark );
                auto* action = menu->addAction ( entryText );
                connect (
                    action,
                    &QAction::triggered,
                    this,
                    [ this, i ]
                    {
                        profile_->setCurrentIndex ( i );
                        if ( pages_->currentIndex () == 0 )
                            pages_->setCurrentIndex ( 1 );
                    }
                );
            }
            more->setMenu ( menu );
            profileBar_->addWidget ( more );
        }
        if ( pages_->currentIndex () == 0 || pages_->currentIndex () == 1 )
        {
            profileBar_->addSpacing ( 6 );
            profileBar_->addWidget ( verticalDivider ( profileHost_ ) );
            profileBar_->addSpacing ( 6 );
            auto* add = new QPushButton;
            add->setIcon ( glyph ( "add" ) );
            add->setIconSize ( QSize ( 24, 24 ) );
            add->setProperty ( "iconButton", true );
            add->setObjectName ( "openAddProfile" );
            add->setAccessibleName ( QStringLiteral ( "添加应用程序" ) );
            add->setToolTip ( add->accessibleName () );
            const bool showLabel = count == 1 && width () >= 1100;
            if ( showLabel )
                add->setText ( add->accessibleName () );
            add->setStyleSheet (
                "QPushButton{border:1px solid transparent;border-radius:4px;background:transparent;padding:0 12px 0 "
                "8px;font-size:14px;font-weight:600;color:#fbfbfb;}QPushButton:hover{background:#333333;border-color:#"
                "777777;color:#00ead0;}"
            );
            add->setFixedSize ( showLabel ? 158 : 44, 44 );
            connect (
                add,
                &QPushButton::clicked,
                this,
                [ this ]
                {
                    openAddAppDrawer ();
                }
            );
            profileBar_->addWidget ( add );
        }
    }
    void syncCanvases ()
    {
        if ( buttonCanvas_ )
        {
            auto       values    = globalBindings ( draft_ );
            const auto overrides = globalBindings ( draft_, profile_->currentData ().toString () );
            for ( auto it = overrides.cbegin (); it != overrides.cend (); ++it )
                values[ it.key () ] = it.value ();
            auto caption = [] ( QString value )
            {
                static const QMap<QString, QString> names{
                    { "MouseMiddle", QStringLiteral ( "中键" ) },
                    { "MouseBack", QStringLiteral ( "后退" ) },
                    { "MouseForward", QStringLiteral ( "前进" ) },
                    { "WheelMode", QStringLiteral ( "切换滚轮模式" ) },
                    { "Super+Tab", QStringLiteral ( "任务视图" ) },
                    { "VolumeDown", QStringLiteral ( "音量降低" ) },
                    { "VolumeUp", QStringLiteral ( "音量升高" ) },
                    { "Win+Tab", QStringLiteral ( "任务视图" ) },
                    { "Super+D", QStringLiteral ( "显示桌面" ) },
                    { "Win+D", QStringLiteral ( "显示桌面" ) },
                    { "Lock", QStringLiteral ( "锁定" ) },
                    { "Ctrl+Tab", QStringLiteral ( "下一个标签页" ) },
                    { "Ctrl+Shift+Tab", QStringLiteral ( "上一个标签页" ) }
                };
                return names.value ( value, value );
            };
            const auto left = values.value ( "thumb.left" ), right = values.value ( "thumb.right" );
            auto       wheel = caption ( left ) + QStringLiteral ( " / " ) + caption ( right );
            for ( const auto& preset : wheelPresets () )
                if ( preset.values == QStringList{ left, right } )
                    wheel = preset.name;
            const bool desktops = values.value ( "00c3.left" ) == loo_ui::platform::desktopNavigation ( false )
                               && values.value ( "00c3.right" ) == loo_ui::platform::desktopNavigation ( true );
            auto       gesture  = desktops ? QStringLiteral ( "手势 · 虚拟桌面" ) : caption ( values.value ( "00c3" ) );
            for ( const auto& preset : gesturePresets () )
                if ( matchesPreset ( values, gestureKeys (), preset.values ) )
                    gesture = QStringLiteral ( "手势 · " ) + preset.name;
            buttonCanvas_->setLabels (
                { caption ( values.value ( "0052" ) ),
                    caption ( values.value ( "00c4" ) ),
                    wheel,
                    caption ( values.value ( "0056" ) ),
                    caption ( values.value ( "0053" ) ),
                    gesture }
            );
        }
        rebuildProfiles ();
    }
    void syncSpeedView ()
    {
        const bool available = dpi_->isEnabled ();
        const bool precise   = extended_->isChecked ();
        dpi_->setVisible ( available && precise );
        dpiUnit_->setVisible ( available && precise );
        dpiPercent_->setVisible ( available && !precise );
        dpiUnavailable_->setVisible ( !available );
        extended_->setEnabled ( available && !dpiChoices_.isEmpty () && dpiChoices_.back () >= 8000 );
        const QSignalBlocker guard ( slider_ );
        const int            percent = int ( native_dpi::to_percent ( dpi_->value (), false ) );
        dpiPercent_->setText ( QString::number ( percent ) + "%" );
        slider_->setRange ( 0, precise ? std::max ( 0, int ( dpiChoices_.size () ) - 1 ) : 100 );
        int sliderPos = percent;
        if ( precise && !dpiChoices_.isEmpty () )
        {
            const auto found = std::min_element (
                dpiChoices_.cbegin (),
                dpiChoices_.cend (),
                [ this ] ( int a, int b )
                {
                    return qAbs ( a - dpi_->value () ) < qAbs ( b - dpi_->value () );
                }
            );
            sliderPos = int ( found - dpiChoices_.cbegin () );
        }
        slider_->setValue ( sliderPos );
    }
    int drawerWidth () const
    {
        return std::clamp ( width () / 3, 352, 480 );
    }
    void resizeEvent ( QResizeEvent* event ) override
    {
        QMainWindow::resizeEvent ( event );
        if ( !headerInset_ )
            return;
        if ( event->oldSize ().isValid () && ( event->oldSize ().width () >= 1100 ) != ( width () >= 1100 ) && profile_
             && pages_ )
            rebuildProfiles ();
        headerInset_->setFixedWidth ( 0 );
        if ( rightDrawerHost_ )
            rightDrawerHost_->setFixedWidth ( drawerWidth () );
        if ( heading_ && pages_ )
        {
            const bool editing =
                addAppDrawerOpen_
                || ( pages_->currentIndex () == 0 && pointerCanvas_ && pointerCanvas_->selectedIndex () >= 0 )
                || ( pages_->currentIndex () == 1 && buttonCanvas_ && buttonCanvas_->selectedIndex () >= 0 );
            heading_->setVisible ( !editing );
        }
    }
    QWidget* settingsPage ()
    {
        auto* page = new QWidget;
        auto* body = new QHBoxLayout ( page );
        body->setContentsMargins ( 0, 0, 0, 0 );
        body->setSpacing ( 0 );
        pointerCanvas_ = new loo_ui::DeviceCanvas;
        pointerCanvas_->setMode ( loo_ui::DeviceMode::Pointer );
        body->addWidget ( pointerCanvas_, 1 );
        auto* drawer = new QWidget;
        drawer->setObjectName ( "drawer" );
        auto* drawerOuter = new QVBoxLayout ( drawer );
        drawerOuter->setContentsMargins ( 0, 0, 0, 0 );
        drawerOuter->setSpacing ( 0 );
        auto* drawerHead = new QWidget ( drawer );
        drawerHead->setObjectName ( "drawerHead" );
        drawerHead->setStyleSheet ( "QWidget#drawerHead{background:#141414;border-bottom:1px solid #242424;}" );
        auto* top = new QHBoxLayout ( drawerHead );
        top->setContentsMargins ( 24, 18, 20, 16 );
        auto* title = new QLabel ( QStringLiteral ( "滚轮" ), drawerHead );
        title->setStyleSheet ( "font-size:22px;font-weight:700;background:transparent;border:0;" );
        top->addWidget ( title );
        top->addStretch ();
        auto* close = new QPushButton ( drawerHead );
        close->setIcon ( glyph ( "close" ) );
        close->setIconSize ( QSize ( 24, 24 ) );
        close->setProperty ( "iconButton", true );
        close->setObjectName ( "closePointerDrawer" );
        close->setAccessibleName ( QStringLiteral ( "关闭侧栏" ) );
        close->setFixedSize ( 36, 36 );
        top->addWidget ( close );
        drawerOuter->addWidget ( drawerHead );
        auto* layout = new QVBoxLayout;
        layout->setContentsMargins ( 24, 20, 24, 24 );
        drawerOuter->addLayout ( layout, 1 );
        rightDrawerStack_->addWidget ( drawer );
        auto* group = new QGroupBox ( drawer );
        group->setStyleSheet ( "QGroupBox{border:0;margin:0;padding:8px 0;}" );
        auto* form = new QFormLayout ( group );
        form->setFieldGrowthPolicy ( QFormLayout::AllNonFixedFieldsGrow );
        form->setRowWrapPolicy ( QFormLayout::WrapAllRows );
        form->setVerticalSpacing ( 20 );
        auto* dpiRow    = new QWidget ( group );
        auto* dpiLayout = new QHBoxLayout ( dpiRow );
        dpiLayout->setContentsMargins ( 0, 0, 0, 0 );
        slider_ = new QSlider ( Qt::Horizontal, dpiRow );
        slider_->setMinimumHeight ( 30 );
        dpiUnavailable_ = new QLabel ( QStringLiteral ( "未读取" ), dpiRow );
        dpi_            = new SensitivityBox ( dpiRow, dpiChoices_ );
        dpi_->setRange ( 100, 8000 );
        dpi_->setStyleSheet (
            "QSpinBox#pointerDpi{background:#222;color:#fafafa;border:1px solid #505050;border-radius:7px;padding:6px "
            "12px;font-size:16px;selection-background-color:#163531;selection-color:#fafafa;}QSpinBox#pointerDpi:focus{"
            "border-color:#00ead0;}"
        );
        dpi_->setMinimumWidth ( 84 );
        dpi_->setKeyboardTracking ( false );
        dpi_->setEnabled ( false );
        slider_->setEnabled ( false );
        auto* valueLayout = new QVBoxLayout;
        valueLayout->setSpacing ( 14 );
        auto* details = new QLabel (
            QStringLiteral ( "使用 8K DPI 传感器更快速、更精准地办公，可调节指针速度和精度以适应高分辨率显示器。" )
        );
        details->setWordWrap ( true );
        details->setStyleSheet ( "font-size:13px;color:#c6c6c6;line-height:1.4;" );
        valueLayout->addWidget ( details );
        extended_ = new Toggle ( QStringLiteral ( "将传感器范围扩展至 8K DPI" ), dpiRow );
        extended_->setObjectName ( "extendedDpi" );
        extended_->setChecked (
            runtime_ && QSettings ( "loo", "logi-option-open" ).value ( "extendedDpi", false ).toBool ()
        );
        extended_->setEnabled ( false );
        valueLayout->addWidget ( extended_ );
        auto* readout = new QHBoxLayout;
        readout->addWidget ( new QLabel ( QStringLiteral ( "指针速度" ) ) );
        readout->addStretch ();
        readout->addWidget ( dpi_ );
        readout->addWidget ( dpiUnavailable_ );
        dpiUnit_    = new QLabel ( "DPI" );
        dpiPercent_ = new QLabel;
        dpiPercent_->setStyleSheet ( "color:#00deca;font-weight:600;" );
        readout->addWidget ( dpiPercent_ );
        readout->addWidget ( dpiUnit_ );
        connect (
            extended_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool enabled )
            {
                if ( loading_ )
                    return;
                if ( runtime_ )
                    QSettings ( "loo", "logi-option-open" ).setValue ( "extendedDpi", enabled );
                if ( !enabled && dpi_->value () > 4000 )
                    dpi_->setValue ( 4000 );
                syncSpeedView ();
                updatePointerSummary ();
            }
        );
        valueLayout->addLayout ( readout );
        valueLayout->addWidget ( slider_ );
        dpiLayout->addLayout ( valueLayout );
        dpi_->hide ();
        form->addRow ( dpiRow );
        auto* speedRow    = new QWidget ( group );
        auto* speedLayout = new QHBoxLayout ( speedRow );
        speedLayout->setContentsMargins ( 0, 0, 0, 0 );
        thumbSpeed_ = new QSlider ( Qt::Horizontal, speedRow );
        thumbSpeed_->setObjectName ( "thumbSpeed" );
        thumbSpeed_->setMinimumHeight ( 30 );
        thumbSpeed_->setRange ( 10, 200 );
        thumbSpeed_->setValue ( 100 );
        auto* percent = new QLabel ( "100%" );
        percent->setMinimumWidth ( 50 );
        speedLayout->addWidget ( thumbSpeed_ );
        speedLayout->addWidget ( percent );
        form->addRow ( QStringLiteral ( "拇指滚轮速度（全局）" ), speedRow );
        connect (
            thumbSpeed_,
            &QSlider::valueChanged,
            this,
            [ this, percent ] ( int value )
            {
                percent->setText ( QString::number ( value ) + "%" );
                if ( loading_ )
                    return;
                draft_ = replaceGlobalBinding ( draft_, "thumb.speed", QString::number ( value ) );
                const QSignalBlocker block ( advanced_ );
                advanced_->setPlainText ( draft_ );
                updatePointerSummary ();
                scheduleSave ();
            }
        );
        direction_       = new QWidget ( group );
        auto* directions = new QVBoxLayout ( direction_ );
        directions->setContentsMargins ( 0, 0, 0, 0 );
        directions->addWidget ( new QLabel ( "滚动方向" ) );
        inverted_ = new QRadioButton ( "已反转", direction_ );
        standard_ = new QRadioButton ( "标准", direction_ );
        for ( auto* radio : { inverted_, standard_ } )
        {
            radio->setStyleSheet (
                "QRadioButton{padding:5px "
                "0;spacing:12px;}QRadioButton::indicator{background:#333;width:18px;height:18px;border-radius:9px;}"
                "QRadioButton::indicator:checked{background:#111;border:5px solid #00d8c6;width:8px;height:8px;}"
            );
            directions->addWidget ( radio );
        }
        direction_->setEnabled ( false );
        form->addRow ( direction_ );
        connect (
            inverted_,
            &QRadioButton::clicked,
            this,
            [ this ]
            {
                setSetting ( "invert", 1 );
            }
        );
        connect (
            standard_,
            &QRadioButton::clicked,
            this,
            [ this ]
            {
                setSetting ( "invert", 0 );
            }
        );
        for (
            const auto& pair : QList<QPair<QString, QString>>{
                { QStringLiteral ( "ratchet" ), QStringLiteral ( "逐行模式" ) },
                { QStringLiteral ( "hires" ), QStringLiteral ( "高分辨率滚动" ) },
                { QStringLiteral ( "thumb-invert" ), QStringLiteral ( "反转拇指滚轮" ) }
            }
        )
        {
            auto* check = new Toggle ( pair.second, group );
            check->setEnabled ( false );
            checks_.insert ( pair.first, check );
            form->addRow ( check );
            connect (
                check,
                &QCheckBox::toggled,
                this,
                [ this, key = pair.first ] ( bool value )
                {
                    setSetting ( key, value ? 1 : 0 );
                }
            );
        }
        auto* shiftBox    = new QWidget ( group );
        auto* shiftLayout = new QVBoxLayout ( shiftBox );
        shiftLayout->setContentsMargins ( 0, 0, 0, 0 );
        shiftToggle_ = new Toggle ( "SmartShift", shiftBox );
        shiftToggle_->setEnabled ( false );
        shiftLayout->addWidget ( shiftToggle_ );
        auto* hint = new QLabel ( "快速滚动时，自动将滚轮从逐行滚动切换为疾速滚动。" );
        hint->setWordWrap ( true );
        shiftLayout->addWidget ( hint );
        shiftControl_ = new QWidget;
        auto* scale   = new QVBoxLayout ( shiftControl_ );
        scale->setContentsMargins ( 0, 10, 0, 0 );
        auto* scaleHeader = new QHBoxLayout;
        scaleHeader->addWidget ( new QLabel ( "灵敏度值" ) );
        scaleHeader->addStretch ();
        auto* sensitivity = new QLabel ( "83%" );
        sensitivity->setStyleSheet ( "color:#00d8c6;font-weight:600;" );
        scaleHeader->addWidget ( sensitivity );
        scale->addLayout ( scaleHeader );
        smartShift_ = new QSlider ( Qt::Horizontal );
        smartShift_->setObjectName ( "shiftSensitivity" );
        smartShift_->setRange ( 0, 100 );
        smartShift_->setValue ( 83 );
        smartShift_->setMinimumHeight ( 30 );
        smartShift_->setTracking ( false );
        scale->addWidget ( smartShift_ );
        shiftLayout->addWidget ( shiftControl_ );
        shiftControl_->hide ();
        form->addRow ( shiftBox );
        connect (
            shiftToggle_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool enabled )
            {
                shiftControl_->setVisible ( enabled );
                if ( !loading_ )
                    setSetting (
                        "smartshift",
                        enabled ? int ( native_smartshift::threshold ( smartShift_->value () ) ) : 0
                    );
            }
        );
        connect (
            smartShift_,
            &QSlider::sliderMoved,
            this,
            [ sensitivity ] ( int value )
            {
                sensitivity->setText ( QString::number ( value ) + "%" );
            }
        );
        connect (
            smartShift_,
            &QSlider::valueChanged,
            this,
            [ this, sensitivity ] ( int value )
            {
                sensitivity->setText ( QString::number ( value ) + "%" );
                if ( loading_ )
                    return;
                savedSensitivity_ = value;
                setSetting ( "smartshift", int ( native_smartshift::threshold ( value ) ) );
            }
        );
        connect (
            slider_,
            &QSlider::valueChanged,
            this,
            [ this ] ( int index )
            {
                if ( loading_ || dpiChoices_.isEmpty () )
                    return;
                if ( !extended_->isChecked () )
                {
                    dpiPercent_->setText ( QString::number ( index ) + "%" );
                    dpi_->setValue ( int ( native_dpi::from_percent ( index, false ) ) );
                    return;
                }
                if ( index < 0 || index >= dpiChoices_.size () )
                    return;
                const QSignalBlocker block ( dpi_ );
                dpi_->setValue ( dpiChoices_[ index ] );
                setSetting ( QStringLiteral ( "dpi" ), dpiChoices_[ index ] );
            }
        );
        connect (
            dpi_,
            &QSpinBox::valueChanged,
            this,
            [ this ] ( int value )
            {
                if ( loading_ )
                    return;
                if ( !dpiChoices_.isEmpty () )
                {
                    const auto nearest = std::min_element (
                        dpiChoices_.cbegin (),
                        dpiChoices_.cend (),
                        [ value ] ( int a, int b )
                        {
                            return qAbs ( a - value ) < qAbs ( b - value );
                        }
                    );
                    QSignalBlocker input ( dpi_ ), track ( slider_ );
                    value = *nearest;
                    dpi_->setValue ( value );
                    if ( extended_->isChecked () )
                        slider_->setValue ( int ( nearest - dpiChoices_.cbegin () ) );
                }
                setSetting ( QStringLiteral ( "dpi" ), value );
            }
        );
        layout->addWidget ( group );

        layout->addStretch ();
        pointerCanvas_->selected = [ this, drawer, title, form, dpiRow, speedRow, shiftBox ] ( int index )
        {
            addAppDrawerOpen_ = false;
            form->setRowVisible ( speedRow, index == 2 );
            pointerCanvas_->setSelected ( index );
            title->setText (
                QStringList{
                    QStringLiteral ( "滚轮" ),
                    QStringLiteral ( "指针速度" ),
                    QStringLiteral ( "拇指滚轮" )
                }[ index ]
            );
            form->setRowVisible ( dpiRow, index == 1 );
            if ( index == 1 )
                syncSpeedView ();
            form->setRowVisible ( shiftBox, index == 0 );
            form->setRowVisible ( direction_, index == 0 );
            for ( auto it = checks_.cbegin (); it != checks_.cend (); ++it )
                form->setRowVisible ( it.value (), it.key () == "thumb-invert" ? index == 2 : index == 0 );
            navigation_->hide ();
            heading_->hide ();
            headerInset_->setFixedWidth ( 0 );
            if ( titleBar_ )
                titleBar_->hide ();
            rightDrawerStack_->setCurrentWidget ( drawer );
            rightDrawerHost_->setFixedWidth ( drawerWidth () );
            rightDrawerHost_->show ();
            Reveal::enter ( rightDrawerHost_, { 36, 0 } );
        };
        connect (
            close,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                rightDrawerHost_->hide ();
                if ( titleBar_ )
                    titleBar_->show ();
                pointerCanvas_->setSelected ( -1 );
                navigation_->show ();
                heading_->show ();
                headerInset_->setFixedWidth ( 0 );
            }
        );
        return page;
    }

    struct Preset
    {
        QString     name;
        QStringList values;
    };
    static QStringList gestureKeys ()
    {
        return { "00c3", "00c3.left", "00c3.right", "00c3.up", "00c3.down" };
    }
    static QList<Preset> wheelPresets ()
    {
        using loo_ui::platform::desktopNavigation;
        return {
            { "音量升高/降低", { "VolumeDown", "VolumeUp" } },
            { "标签页导航", { "Ctrl+Shift+Tab", "Ctrl+Tab" } },
            { "水平滚动", { "ScrollLeft", "ScrollRight" } },
            { "缩放", { "ZoomOut", "ZoomIn" } },
            { "上一曲/下一曲", { "PreviousTrack", "NextTrack" } },
            { "切换虚拟桌面", { desktopNavigation ( false ), desktopNavigation ( true ) } },
            { "前进/后退", { "MouseBack", "MouseForward" } },
            { "应用导航", { "Alt+Shift+Tab", "Alt+Tab" } },
            { "无动作", { "None", "None" } }
        };
    }
    static QList<Preset> gesturePresets ()
    {
        using loo_ui::platform::actionShortcut;
        using loo_ui::platform::desktopNavigation;
        return {
            { "虚拟桌面",
                { actionShortcut ( "Super+Tab" ),
                    desktopNavigation ( false ),
                    desktopNavigation ( true ),
                    actionShortcut ( "Super" ),
                    actionShortcut ( "Super+D" ) } },
            { "媒体控制", { "PlayPause", "PreviousTrack", "NextTrack", "VolumeUp", "VolumeDown" } },
            { "窗口管理",
                { "Alt+Tab",
                    actionShortcut ( "Super+Left" ),
                    actionShortcut ( "Super+Right" ),
                    actionShortcut ( "Super+Up" ),
                    actionShortcut ( "Super+D" ) } },
            { "应用程序导航",
                { "Alt+Tab", "Alt+Shift+Tab", "Alt+Tab", actionShortcut ( "Super" ), actionShortcut ( "Super+D" ) } },
            { "排列窗口",
                { "Alt+Tab",
                    actionShortcut ( "Super+Left" ),
                    actionShortcut ( "Super+Right" ),
                    actionShortcut ( "Super+Up" ),
                    actionShortcut ( "Super+Down" ) } }
        };
    }
    static bool matchesPreset ( const auto& entries, const QStringList& keys, const QStringList& values )
    {
        for ( int i = 0; i < keys.size (); ++i )
            if ( entries.value ( keys[ i ] ) != values[ i ] )
                return false;
        return true;
    }
    QWidget* mappingsPage ()
    {
        auto* outer = new QWidget;
        auto* body  = new QVBoxLayout ( outer );
        body->setContentsMargins ( 0, 0, 0, 0 );
        body->setSpacing ( 6 );
        buttonCanvas_ = new loo_ui::DeviceCanvas;
        body->addWidget ( buttonCanvas_, 1 );
        auto* customizeRow = new QHBoxLayout;
        customizeRow->setContentsMargins ( 0, 0, 0, 12 );
        customizeRow->addStretch ();
        auto* customizeBtn = new QPushButton ( QStringLiteral ( "自定义" ), outer );
        customizeBtn->setObjectName ( "buttonsCustomizePill" );
        customizeBtn->setCursor ( Qt::PointingHandCursor );
        customizeBtn->setFixedSize ( 94, 38 );
        customizeBtn->setStyleSheet (
            "QPushButton#buttonsCustomizePill{background:#00ead0;color:#000000;border:0;border-radius:19px;font-size:"
            "14px;font-weight:700;padding:0;}QPushButton#buttonsCustomizePill:hover{background:#03dbc3;}"
        );
        customizeRow->addWidget ( customizeBtn );
        customizeRow->addStretch ();
        body->addLayout ( customizeRow );
        auto* drawer = new QWidget;
        drawer->setObjectName ( "drawer" );
        auto* drawerOuter = new QVBoxLayout ( drawer );
        drawerOuter->setContentsMargins ( 0, 0, 0, 0 );
        drawerOuter->setSpacing ( 0 );
        auto* drawerHead = new QWidget ( drawer );
        drawerHead->setObjectName ( "drawerHead" );
        drawerHead->setStyleSheet ( "QWidget#drawerHead{background:#141414;border-bottom:1px solid #242424;}" );
        auto* top = new QHBoxLayout ( drawerHead );
        top->setContentsMargins ( 24, 18, 20, 16 );
        auto* title = new QLabel ( drawerHead );
        title->setStyleSheet ( "font-size:22px;font-weight:700;background:transparent;border:0;" );
        top->addWidget ( title );
        top->addStretch ();
        auto* close = new QPushButton ( drawerHead );
        close->setIcon ( glyph ( "close" ) );
        close->setIconSize ( QSize ( 24, 24 ) );
        close->setProperty ( "iconButton", true );
        close->setObjectName ( "closeButtonDrawer" );
        close->setAccessibleName ( QStringLiteral ( "关闭侧栏" ) );
        close->setFixedSize ( 36, 36 );
        top->addWidget ( close );
        drawerOuter->addWidget ( drawerHead );
        auto* drawerLayout = new QVBoxLayout;
        drawerLayout->setContentsMargins ( 24, 18, 24, 20 );
        drawerOuter->addLayout ( drawerLayout, 1 );
        rightDrawerStack_->addWidget ( drawer );
        auto* section = new QLabel ( QStringLiteral ( "推荐" ) );
        section->setStyleSheet ( "font-size:17px;font-weight:600;padding:10px 0;" );
        drawerLayout->addWidget ( section );
        auto* filter = new QLineEdit;
        filter->setPlaceholderText ( QStringLiteral ( "搜索动作或快捷键" ) );
        filter->setClearButtonEnabled ( true );
        filter->setObjectName ( "filterActions" );
        drawerLayout->addWidget ( filter );
        auto* choices = new loo_ui::ActionList;
        connect ( filter, &QLineEdit::textChanged, choices, &loo_ui::ActionList::search );
        choices->setObjectName ( "actionChoices" );
        choices->setUniformItemSizes ( true );
        choices->setStyleSheet ( "QListWidget{background:transparent;border:0;outline:0;}" );
        choices->setMouseTracking ( true );
        choices->setVerticalScrollMode ( QAbstractItemView::ScrollPerPixel );
        choices->viewport ()->setCursor ( Qt::PointingHandCursor );
        choices->setItemDelegate ( new OptionRows ( choices ) );
        drawerLayout->addWidget ( choices, 1 );
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable ( true );
        scroll->setFrameShape ( QFrame::NoFrame );
        drawerLayout->addWidget ( scroll );
        auto* page = new QWidget;
        auto* form = new QFormLayout ( page );
        form->setRowWrapPolicy ( QFormLayout::WrapAllRows );
        form->setVerticalSpacing ( 20 );
        const QStringList suggestions{
            QStringLiteral ( "Ctrl+X" ),
            QStringLiteral ( "Ctrl+C" ),
            QStringLiteral ( "Ctrl+V" ),
            QStringLiteral ( "Ctrl+Z" ),
            QStringLiteral ( "Ctrl+Y" ),
            QStringLiteral ( "MouseMiddle" ),
            QStringLiteral ( "MouseBack" ),
            QStringLiteral ( "MouseForward" ),
            QStringLiteral ( "WheelMode" ),
            QStringLiteral ( "Super+Tab" ),
            QStringLiteral ( "Super+D" ),
            QStringLiteral ( "Super" ),
            QStringLiteral ( "Ctrl+Alt+Left" ),
            QStringLiteral ( "Ctrl+Alt+Right" ),
            QStringLiteral ( "VolumeDown" ),
            QStringLiteral ( "VolumeUp" ),
            QStringLiteral ( "Mute" ),
            QStringLiteral ( "PlayPause" ),
            QStringLiteral ( "Ctrl+Tab" ),
            QStringLiteral ( "Ctrl+Shift+Tab" )
        };
        const QList<QPair<QString, QString>> controls{
            { QStringLiteral ( "0052" ), QStringLiteral ( "按下滚轮" ) },
            { QStringLiteral ( "0053" ), QStringLiteral ( "后退按钮" ) },
            { QStringLiteral ( "0056" ), QStringLiteral ( "前进按钮" ) },
            { QStringLiteral ( "00C4" ), QStringLiteral ( "顶部按钮" ) },
            { QStringLiteral ( "00C3" ), QStringLiteral ( "单击" ) },
            { QStringLiteral ( "00C3.left" ), QStringLiteral ( "按住并向左移动" ) },
            { QStringLiteral ( "00C3.right" ), QStringLiteral ( "按住并向右移动" ) },
            { QStringLiteral ( "00C3.up" ), QStringLiteral ( "按住并向上移动" ) },
            { QStringLiteral ( "00C3.down" ), QStringLiteral ( "按住并向下移动" ) },
            { QStringLiteral ( "thumb.left" ), QStringLiteral ( "向左滚动" ) },
            { QStringLiteral ( "thumb.right" ), QStringLiteral ( "向右滚动" ) }
        };
        for ( const auto& pair : controls )
        {
            auto* choice = new ChoiceBox ( page );
            choice->setEditable ( true );
            choice->setObjectName ( QStringLiteral ( "binding_" ) + pair.first.toLower () );
            const QMap<QString, QString> actionNames{
                { "Ctrl+X", "剪切" },
                { "Ctrl+C", "复制" },
                { "Ctrl+V", "粘贴" },
                { "Ctrl+Z", "撤销" },
                { "Ctrl+Y", "重做" },
                { "MouseMiddle", QStringLiteral ( "中键" ) },
                { "MouseBack", QStringLiteral ( "后退" ) },
                { "MouseForward", QStringLiteral ( "前进" ) },
                { "WheelMode", QStringLiteral ( "切换滚轮模式" ) },
                { "Lock", QStringLiteral ( "锁定" ) },
                { "Super+Tab", QStringLiteral ( "任务视图" ) },
                { "Super+D", QStringLiteral ( "显示桌面" ) },
                { "Super", QStringLiteral ( "应用概览" ) },
                { "Ctrl+Alt+Left", QStringLiteral ( "上一个桌面" ) },
                { "Ctrl+Alt+Right", QStringLiteral ( "下一个桌面" ) },
                { "VolumeDown", QStringLiteral ( "降低音量" ) },
                { "VolumeUp", QStringLiteral ( "提高音量" ) },
                { "Mute", QStringLiteral ( "静音" ) },
                { "PlayPause", QStringLiteral ( "播放 / 暂停" ) },
                { "Ctrl+Tab", QStringLiteral ( "下一个标签页" ) },
                { "Ctrl+Shift+Tab", QStringLiteral ( "上一个标签页" ) }
            };
            for ( const auto& action : suggestions )
                choice->addItem (
                    actionNames.value ( action, action ),
                    action == "Ctrl+Alt+Left"    ? loo_ui::platform::desktopNavigation ( false )
                    : action == "Ctrl+Alt+Right" ? loo_ui::platform::desktopNavigation ( true )
                                                 : loo_ui::platform::actionShortcut ( action )
                );
            bindings_.insert ( pair.first.toLower (), choice );
            form->addRow ( pair.second, choice );
            connect (
                choice,
                &QComboBox::currentTextChanged,
                this,
                [ this, choice, key = pair.first ] ( const QString& text )
                {
                    if ( loading_ )
                        return;
                    const auto value =
                        choice->currentIndex () >= 0 && text == choice->itemText ( choice->currentIndex () )
                            ? choice->currentData ().toString ()
                            : text;
                    draft_ = replaceGlobalBinding ( draft_, key, value, profile_->currentData ().toString () );
                    const QSignalBlocker block ( advanced_ );
                    advanced_->setPlainText ( draft_ );
                    scheduleSave ();
                }
            );
        }
        scroll->setWidget ( page );
        auto* smart = new FooterAction ( QStringLiteral ( "SMART ACTIONS" ), QStringLiteral ( "›" ), drawer );
        smart->setObjectName ( "bindingSmart" );
        drawerLayout->addWidget ( smart );
        auto* more = new FooterAction ( QStringLiteral ( "其他动作" ), QStringLiteral ( "›" ), drawer );
        more->setObjectName ( "bindingMore" );
        drawerLayout->addWidget ( more );
        auto* custom = new FooterAction ( QStringLiteral ( "自定义快捷键" ), QStringLiteral ( "›" ), drawer );
        custom->setObjectName ( "bindingCustom" );
        drawerLayout->addWidget ( custom );
        const QStringList prefixes{ "0052", "00c4", "thumb.", "0056", "0053", "00c3" };
        auto render = [ this, choices, section, scroll, more, custom, smart, prefixes, filter ] ( int index, int mode )
        {
            {
                const QSignalBlocker block ( filter );
                filter->clear ();
            }
            filter->setVisible ( mode == 1 );
            const bool        wheel = index == 2, gesture = index == 5, editing = mode == 2;
            const QStringList keys = wheel                ? QStringList{ "thumb.left", "thumb.right" }
                                   : gesture && mode == 0 ? gestureKeys ()
                                                          : QStringList{ prefixes[ index ] };
            choices->setProperty ( "keys", keys );
            choices->setProperty ( "mode", mode );
            choices->clear ();
            choices->setVisible ( !editing );
            scroll->setVisible ( editing );
            more->setVisible ( !wheel && !editing );
            more->setText ( mode == 1 ? QStringLiteral ( "返回推荐" ) : QStringLiteral ( "其他动作" ) );
            smart->setVisible ( !editing );
            custom->setText (
                editing   ? QStringLiteral ( "返回推荐" )
                : wheel   ? QStringLiteral ( "自定义左右动作" )
                : gesture ? QStringLiteral ( "自定义手势" )
                          : QStringLiteral ( "自定义快捷键" )
            );
            section->setText (
                editing     ? "自定义"
                : mode == 1 ? ( gesture ? "单击动作" : "其他动作" )
                : gesture   ? "手势预设"
                            : "推荐"
            );
            if ( editing )
                return;
            auto       entries   = globalBindings ( draft_ );
            const auto overrides = globalBindings ( draft_, profile_->currentData ().toString () );
            for ( auto it = overrides.cbegin (); it != overrides.cend (); ++it )
                entries[ it.key () ] = it.value ();
            auto append = [ & ] ( const Preset& preset )
            {
                auto* row = new QListWidgetItem ( preset.name, choices );
                row->setData ( Qt::UserRole, preset.values );
                row->setToolTip ( preset.values.join ( "  /  " ) );
                if ( matchesPreset ( entries, keys, preset.values ) )
                    choices->setCurrentItem ( row );
            };
            if ( wheel || ( gesture && mode == 0 ) )
            {
                for ( const auto& preset : wheel ? wheelPresets () : gesturePresets () )
                    append ( preset );
                return;
            }
            const QList<QStringList> recommended{
                { "MouseMiddle", "WheelMode", "Super+Tab", "Super+D" },
                { "Super+L", "WheelMode", "PrintScreen", "Super+Tab" },
                {},
                { "MouseForward", "Ctrl+V", "VolumeUp", "Ctrl+Y", "Super+Tab" },
                { "MouseBack", "Ctrl+C", "VolumeDown", "Ctrl+Z", "Super+Tab" },
                {}
            };
            const QList<Preset> actions{
                { "中键", { "MouseMiddle" } },
                { "切换滚轮模式", { "WheelMode" } },
                { "任务视图", { "Super+Tab" } },
                { "显示桌面", { "Super+D" } },
                { "锁定", { "Super+L" } },
                { "屏幕截图", { "PrintScreen" } },
                { "前进", { "MouseForward" } },
                { "粘贴", { "Ctrl+V" } },
                { "提高音量", { "VolumeUp" } },
                { "重做", { "Ctrl+Y" } },
                { "后退", { "MouseBack" } },
                { "复制", { "Ctrl+C" } },
                { "降低音量", { "VolumeDown" } },
                { "撤销", { "Ctrl+Z" } },
                { "全选", { "Ctrl+A" } },
                { "保存", { "Ctrl+S" } },
                { "查找", { "Ctrl+F" } },
                { "放大", { "ZoomIn" } },
                { "缩小", { "ZoomOut" } },
                { "重置缩放", { "Ctrl+0" } },
                { "向左滚动", { "ScrollLeft" } },
                { "向右滚动", { "ScrollRight" } },
                { "新建标签页", { "Ctrl+T" } },
                { "关闭标签页", { "Ctrl+W" } },
                { "重新打开标签页", { "Ctrl+Shift+T" } },
                { "新建窗口", { "Ctrl+N" } },
                { "刷新", { "Ctrl+R" } },
                { "静音", { "Mute" } },
                { "播放 / 暂停", { "PlayPause" } },
                { "上一曲", { "PreviousTrack" } },
                { "下一曲", { "NextTrack" } },
                { "上一个标签页", { "Ctrl+Shift+Tab" } },
                { "下一个标签页", { "Ctrl+Tab" } },
                { "切换应用", { "Alt+Tab" } },
                { "无动作", { "None" } }
            };
            auto add = [ & ] ( const Preset& p )
            {
                append ( { p.name, { loo_ui::platform::actionShortcut ( p.values.first () ) } } );
            };
            if ( mode == 1 )
            {
                using List = loo_ui::ActionList;
                choices->group ( "计算机功能" );
                auto entry = [ & ] ( QString name, QString command, QString symbol, QString picker = {} )
                {
                    add ( { name, { command } } );
                    auto* row = choices->item ( choices->count () - 1 );
                    row->setData ( List::Symbol, symbol );
                    if ( !picker.isEmpty () )
                        row->setData ( List::Picker, picker );
                };
                entry ( "打开文件", "Open", "▤", "file" );
                entry ( "打开文件夹", "Open", "▱", "folder" );
                entry ( "打开应用程序", "Open", "⊞", "app" );
                entry ( "撤销", "Ctrl+Z", "↶" );
                entry ( "重做", "Ctrl+Y", "↷" );
                entry ( "复制", "Ctrl+C", "❐" );
                entry ( "剪切", "Ctrl+X", "✂" );
                entry ( "粘贴", "Ctrl+V", "▣" );
                entry ( "全选", "Ctrl+A", "▤" );
                entry ( "保存", "Ctrl+S", "◫" );
                entry ( "查找", "Ctrl+F", "⌕" );
                choices->group ( "导航与标签页" );
                for ( const auto& p : actions )
                {
                    const auto code = p.values.first ();
                    if ( QStringList{
                             "Ctrl+T",
                             "Ctrl+W",
                             "Ctrl+Shift+T",
                             "Ctrl+N",
                             "Ctrl+R",
                             "Ctrl+Shift+Tab",
                             "Ctrl+Tab",
                             "Alt+Tab"
                         }
                             .contains ( code ) )
                        entry ( p.name, code, "⇄" );
                }
                choices->group ( "鼠标与系统" );
                const QStringList skipped{
                    "Ctrl+Z",
                    "Ctrl+Y",
                    "Ctrl+C",
                    "Ctrl+X",
                    "Ctrl+V",
                    "Ctrl+A",
                    "Ctrl+S",
                    "Ctrl+F",
                    "Ctrl+T",
                    "Ctrl+W",
                    "Ctrl+Shift+T",
                    "Ctrl+N",
                    "Ctrl+R",
                    "Ctrl+Shift+Tab",
                    "Ctrl+Tab",
                    "Alt+Tab"
                };
                for ( const auto& p : actions )
                {
                    const auto code = p.values.first ();
                    if ( skipped.contains ( code ) )
                        continue;
                    if ( code == "Mute" )
                        choices->group ( "媒体与窗口" );
                    entry (
                        p.name,
                        code,
                        code.startsWith ( "Mouse" )  ? "◉"
                        : code.contains ( "Volume" ) ? "♫"
                        : code.contains ( "Zoom" )   ? "⊕"
                                                     : "◇"
                    );
                }
            }
            else
                for ( const auto& code : recommended[ index ] )
                    for ( const auto& p : actions )
                        if ( p.values.first () == code )
                            add ( p );
        };
        auto assign = [ this, choices, filter ] ( QListWidgetItem* item, const QStringList& keys )
        {
            using List = loo_ui::ActionList;
            if ( item->data ( List::Group ).toBool () )
            {
                item->setData ( List::Collapsed, !item->data ( List::Collapsed ).toBool () );
                choices->search ( filter->text () );
                return;
            }
            auto values = item->data ( Qt::UserRole ).toStringList ();
            if ( keys.size () != values.size () )
                return;
            const auto profile = profile_->currentData ().toString ();
            const auto picker  = item->data ( List::Picker ).toString ();
            if ( !picker.isEmpty () )
            {
                QFileDialog dialog ( this, item->text () );
                dialog.setFileMode ( picker == "folder" ? QFileDialog::Directory : QFileDialog::ExistingFile );
#ifdef LOGI_GUI_TEST
                dialog.setOption ( QFileDialog::DontUseNativeDialog );
#endif
                choices->clearSelection ();
                if ( dialog.exec () != QDialog::Accepted || dialog.selectedFiles ().isEmpty () )
                    return;
                const QFileInfo target ( dialog.selectedFiles ().first () );
                if ( !target.exists () || target.isDir () != ( picker == "folder" )
                     || ( picker == "app" && !target.isExecutable () ) )
                {
                    message ( QStringLiteral ( "请选择有效的文件、文件夹或可执行程序。" ), true );
                    return;
                }
                QString command = "Open";
#ifdef Q_OS_LINUX
                if ( picker == "app" )
                    command = "Launch";
#endif
                const auto path = target.absoluteFilePath ();
                if ( path.contains ( '\n' ) || path.contains ( '\r' ) || path.contains ( ';' )
                     || path.contains ( ");" ) )
                {
                    message ( QStringLiteral ( "此路径含有动作序列分隔符，无法绑定。" ), true );
                    return;
                }
                values[ 0 ] = command + "(" + path + ")";
            }
            if ( matchesPreset ( globalBindings ( draft_, profile ), keys, values ) )
                return;
            for ( int i = 0; i < keys.size (); ++i )
                draft_ = replaceGlobalBinding ( draft_, keys[ i ], values[ i ], profile );
            setEditors ( draft_, false );
            scheduleSave ( true );
        };
        auto apply = [ assign, choices ] ( QListWidgetItem* item )
        {
            assign ( item, choices->property ( "keys" ).toStringList () );
        };
        connect ( choices, &QListWidget::itemClicked, this, apply );
        choices->dropped = [ this, assign, prefixes ] ( QListWidgetItem* item, QPoint global )
        {
            auto* target = buttonCanvas_->childAt ( buttonCanvas_->mapFromGlobal ( global ) );
            if ( !target )
                return;
            const int index = target->objectName ().section ( '_', -1 ).toInt ();
            if ( index < 0 || index >= prefixes.size () || index == 2 )
                return;
            assign ( item, { prefixes[ index ] } );
        };
        connect (
            more,
            &QPushButton::clicked,
            this,
            [ =, this ]
            {
                render ( buttonCanvas_->selectedIndex (), choices->property ( "mode" ).toInt () == 1 ? 0 : 1 );
            }
        );
        connect (
            custom,
            &QPushButton::clicked,
            this,
            [ =, this ]
            {
                render ( buttonCanvas_->selectedIndex (), choices->property ( "mode" ).toInt () == 2 ? 0 : 2 );
            }
        );
        connect (
            smart,
            &QPushButton::clicked,
            this,
            [ this, prefixes ]
            {
                const int index = buttonCanvas_->selectedIndex ();
                trigger_->setCurrentIndex (
                    trigger_->findData ( index == 2 ? QStringLiteral ( "thumb.left" ) : prefixes[ index ] )
                );
                pages_->setCurrentIndex ( 2 );
                openSmartEditor ( true );
            }
        );
        connect (
            profile_,
            &QComboBox::currentIndexChanged,
            this,
            [ this, choices, render ]
            {
                if ( buttonCanvas_->selectedIndex () >= 0 )
                    render ( buttonCanvas_->selectedIndex (), choices->property ( "mode" ).toInt () );
            }
        );
        buttonCanvas_->selected = [ this, drawer, title, form, prefixes, render, customizeBtn ] ( int index )
        {
            addAppDrawerOpen_ = false;
            buttonCanvas_->setSelected ( index );
            title->setText (
                QStringList{
                    QStringLiteral ( "中键" ),
                    QStringLiteral ( "顶部按钮" ),
                    QStringLiteral ( "拇指滚轮" ),
                    QStringLiteral ( "前进" ),
                    QStringLiteral ( "后退" ),
                    QStringLiteral ( "手势" )
                }[ index ]
            );
            render ( index, 0 );
            for ( auto it = bindings_.cbegin (); it != bindings_.cend (); ++it )
                form->setRowVisible ( it.value (), it.key ().startsWith ( prefixes[ index ] ) );
            customizeBtn->hide ();
            navigation_->hide ();
            heading_->hide ();
            headerInset_->setFixedWidth ( 0 );
            if ( titleBar_ )
                titleBar_->hide ();
            rightDrawerStack_->setCurrentWidget ( drawer );
            rightDrawerHost_->setFixedWidth ( drawerWidth () );
            rightDrawerHost_->show ();
            Reveal::enter ( rightDrawerHost_, { 36, 0 } );
        };
        connect (
            customizeBtn,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( buttonCanvas_ && buttonCanvas_->selected )
                    buttonCanvas_->selected ( 0 );
            }
        );
        connect (
            close,
            &QPushButton::clicked,
            this,
            [ this, customizeBtn ]
            {
                rightDrawerHost_->hide ();
                if ( titleBar_ )
                    titleBar_->show ();
                buttonCanvas_->setSelected ( -1 );
                customizeBtn->show ();
                navigation_->show ();
                heading_->show ();
                headerInset_->setFixedWidth ( 0 );
            }
        );
        return outer;
    }

    QString smartSection () const
    {
        return trigger_->currentData ().toString () == QStringLiteral ( "hotkey" )
                 ? QStringLiteral ( "hotkeys" )
                 : profile_->currentData ().toString ();
    }

    QString smartKey () const
    {
        if ( trigger_->currentData ().toString () != QStringLiteral ( "hotkey" ) )
            return trigger_->currentData ().toString ();
        auto key = hotkey_->keySequence ().toString ( QKeySequence::PortableText );
        return loo_ui::platform::actionShortcut ( key );
    }

    // Store presentation metadata in ignored lines so the existing backup,
    // sync and reload paths keep it together with the trigger it describes.
    static QString smartPrefix ( QString section, QString key )
    {
        const auto id =
            ( section.toLower () + QChar ( 0 ) + key.toLower () ).toUtf8 ().toBase64 ( QByteArray::Base64UrlEncoding );
        return "# UI smart." + QString::fromLatin1 ( id ) + " ";
    }
    QJsonObject smartInfo ( QString section, QString key ) const
    {
        const auto prefix = smartPrefix ( section, key );
        for ( const auto& line : draft_.split ( '\n' ) )
            if ( line.startsWith ( prefix ) )
                return QJsonDocument::fromJson ( line.mid ( prefix.size () ).toUtf8 () ).object ();
        return {};
    }
    void saveSmartInfo ()
    {
        if ( loading_ || smartKey ().isEmpty () )
            return;
        const auto prefix = smartPrefix ( smartSection (), smartKey () );
        auto       lines  = draft_.split ( '\n' );
        lines.removeIf (
            [ & ] ( const QString& line )
            {
                return line.startsWith ( prefix );
            }
        );
        if ( !smartName_->text ().isEmpty () || !smartTag_->text ().isEmpty () )
        {
            const QJsonObject info{ { "name", smartName_->text () }, { "tag", smartTag_->text () } };
            lines.prepend ( prefix + QString::fromUtf8 ( QJsonDocument ( info ).toJson ( QJsonDocument::Compact ) ) );
        }
        draft_ = lines.join ( '\n' );
        const QSignalBlocker block ( advanced_ );
        advanced_->setPlainText ( draft_ );
        scheduleSave ();
    }
    void openSmartEditor ( bool fromButton = false )
    {
        smartTools_->hide ();
        smartFromButton_ = fromButton;
        smartStack_->setCurrentIndex ( 1 );
        heading_->setText ( QStringLiteral ( "编辑 Smart Actions" ) );
        loadSmart ();
        rebuildProfiles ();
    }
    void showSmartLibrary ()
    {
        smartTools_->show ();
        smartFromButton_ = false;
        smartStack_->setCurrentIndex ( 0 );
        heading_->setText ( QStringLiteral ( "Smart Actions" ) );
        rebuildProfiles ();
        refreshSmartCards_ ();
    }
    QWidget* smartLibrary ()
    {
        auto* library = new QWidget;
        auto* row     = new QHBoxLayout ( library );
        row->setContentsMargins ( 12, 8, 16, 20 );
        auto* nav       = new QVBoxLayout;
        auto* templates = new QPushButton ( "模板" );
        auto* manage    = new QPushButton ( "管理" );
        auto* group     = new QButtonGroup ( library );
        for ( auto* button : { templates, manage } )
        {
            button->setCheckable ( true );
            button->setFixedSize ( 92, 40 );
            group->addButton ( button );
            button->setCursor ( Qt::PointingHandCursor );
            button->setStyleSheet (
                "QPushButton{border:1px solid "
                "transparent;border-radius:4px;background:transparent;font-weight:600;color:#fbfbfb;}QPushButton:hover:"
                "!checked{background:#242424;}QPushButton:checked{color:#000000;background:#00ead0;border-color:#"
                "03baa5;}"
            );
        }
        templates->setChecked ( true );
        manage->setObjectName ( "manageActions" );
        nav->addStretch ();
        nav->addWidget ( templates );
        nav->addWidget ( manage );
        nav->addStretch ();
        row->addLayout ( nav );
        row->addStretch ( 1 );
        auto* area = new QWidget;
        area->setMaximumWidth ( 840 );
        row->addWidget ( area, 6 );
        row->addStretch ( 1 );
        auto* content = new QVBoxLayout ( area );
        content->setSpacing ( 14 );
        auto* bar = new QHBoxLayout ( smartTools_ );
        bar->setContentsMargins ( 0, 0, 0, 0 );
        bar->setSpacing ( 18 );
        auto* search = new QLineEdit;
        search->setPlaceholderText ( "搜索 Smart Actions" );
        search->setClearButtonEnabled ( true );
        search->setFixedWidth ( 270 );
        search->setObjectName ( "smartSearch" );
        bar->addWidget ( search );
        auto* create = new QPushButton ( "＋ 创建" );
        create->setObjectName ( "createSmart" );
        create->setCursor ( Qt::PointingHandCursor );
        create->setStyleSheet (
            "QPushButton{background:#00ead0;color:#000000;border:0;border-radius:6px;padding:10px "
            "22px;font-weight:600;}QPushButton:hover{background:#03dbc3;}"
        );
        bar->addWidget ( create );
        auto* banner = new QWidget;
        banner->setObjectName ( "smartBanner" );
        auto* note = new QHBoxLayout ( banner );
        note->setContentsMargins ( 20, 12, 14, 12 );
        auto* tip = new QLabel;
        tip->setWordWrap ( true );
        tip->setTextFormat ( Qt::PlainText );
        banner->setStyleSheet (
            "QWidget#smartBanner{background:#102926;border:1px solid "
            "#00ead0;border-radius:8px;font-size:14px;}QWidget#smartBanner "
            "QLabel{background:transparent;color:#fbfbfb;font-weight:500;border:0;}"
        );
        auto* dismiss = new QPushButton ( "×" );
        dismiss->setFixedSize ( 32, 32 );
        dismiss->setAccessibleName ( "关闭提示" );
        dismiss->setCursor ( Qt::PointingHandCursor );
        dismiss->setStyleSheet (
            "QPushButton{background:transparent;color:#c6c6c6;border:0;border-radius:16px;font-size:18px;padding:0;}"
            "QPushButton:hover{color:#00ead0;background:rgba(0,234,208,0.14);}"
        );
        note->addWidget ( tip, 1 );
        note->addWidget ( dismiss, 0, Qt::AlignTop );
        banner->setMinimumHeight ( 64 );
        connect ( dismiss, &QPushButton::clicked, banner, &QWidget::hide );
        content->addWidget ( banner );
        auto* filters    = new QHBoxLayout;
        auto* categories = new QButtonGroup ( library );
        for ( const auto& label : QStringList{ "全部", "生产力", "浏览器", "开发者", "AI" } )
        {
            auto* tag = new QPushButton ( label );
            tag->setCheckable ( true );
            categories->addButton ( tag );
            tag->setChecked ( label == "全部" );
            tag->setCursor ( Qt::PointingHandCursor );
            tag->setStyleSheet (
                "QPushButton{padding:6px 16px;border:1px solid "
                "transparent;border-radius:5px;background:#242424;color:#fbfbfb;font-size:13px;}QPushButton:hover{"
                "border-color:#595b5b;}QPushButton:checked{background:#00ead0;color:#000000;font-weight:600;}"
            );
            filters->addWidget ( tag );
        }
        filters->addStretch ();
        content->addLayout ( filters );
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable ( true );
        scroll->setFrameShape ( QFrame::NoFrame );
        scroll->setStyleSheet (
            "QScrollArea{background:transparent;border:0;}QScrollArea > QWidget > QWidget{background:transparent;}"
        );
        auto* grid  = new QWidget;
        auto* cards = new QGridLayout ( grid );
        cards->setHorizontalSpacing ( 14 );
        cards->setVerticalSpacing ( 12 );
        cards->setContentsMargins ( 0, 0, 4, 16 );
        cards->setAlignment ( Qt::AlignTop );
        for ( int i = 0; i < 3; ++i )
            cards->setColumnStretch ( i, 1 );
        scroll->setWidget ( grid );
        content->addWidget ( scroll, 1 );
        connect (
            create,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                trigger_->setCurrentIndex ( 0 );
                openSmartEditor ();
                heading_->setText ( "创建 Smart Actions" );
            }
        );
        refreshSmartCards_ = [ this, cards, templates, search, tip, categories ]
        {
            while ( auto* item = cards->takeAt ( 0 ) )
            {
                if ( auto* w = item->widget () )
                {
                    w->hide ();
                    w->deleteLater ();
                }
                delete item;
            }
            const bool browsing = templates->isChecked ();
            for ( auto* tag : categories->buttons () )
                tag->setVisible ( browsing || tag->text () == "全部" );
            tip->setText (
                browsing ? "选择模板，查看操作顺序并选择触发器。添加到触发器后自动保存。"
                         : "选择已有映射，编辑它的触发器和操作。"
            );
            int  count = 0;
            auto card  = [ & ] ( QString title, QString subtitle, QString iconName, auto activate )
            {
                if ( !( title + " " + subtitle ).contains ( search->text ().trimmed (), Qt::CaseInsensitive ) )
                    return;
                auto* button = new QPushButton;
                button->setFixedHeight ( 136 );
                button->setSizePolicy ( QSizePolicy::Ignored, QSizePolicy::Fixed );
                button->setToolTip ( subtitle );
                button->setAccessibleName ( title );
                button->setAccessibleDescription ( subtitle );
                button->setCursor ( Qt::PointingHandCursor );
                button->setStyleSheet (
                    "QPushButton{background:#0b0b0b;border:1px solid "
                    "#1f1f1f;border-radius:8px;}QPushButton:hover,QPushButton:focus{background:#121212;border-color:#"
                    "00ead0;}"
                );
                auto* body = new QVBoxLayout ( button );
                body->setContentsMargins ( 16, 13, 16, 13 );
                body->setSpacing ( 6 );
                auto* mark = new QLabel;
                mark->setPixmap ( glyph ( iconName, QColor ( "#00ead0" ) ).pixmap ( 24, 24 ) );
                mark->setFixedSize ( 24, 24 );
                mark->setAttribute ( Qt::WA_TransparentForMouseEvents );
                mark->setStyleSheet ( "background:transparent;border:0;" );
                auto* name = new QLabel ( title );
                name->setAttribute ( Qt::WA_TransparentForMouseEvents );
                name->setWordWrap ( false );
                name->setTextFormat ( Qt::PlainText );
                name->setSizePolicy ( QSizePolicy::Expanding, QSizePolicy::Preferred );
                name->setStyleSheet ( "background:transparent;color:#fbfbfb;font-size:16px;font-weight:700;border:0;" );
                auto* summary = new QLabel ( subtitle );
                summary->setAttribute ( Qt::WA_TransparentForMouseEvents );
                summary->setWordWrap ( true );
                summary->setTextFormat ( Qt::PlainText );
                summary->setSizePolicy ( QSizePolicy::Expanding, QSizePolicy::Preferred );
                summary->setMinimumHeight ( 18 );
                summary->setMaximumHeight ( 36 );
                summary->setAlignment ( Qt::AlignLeft | Qt::AlignTop );
                summary->setStyleSheet ( "background:transparent;color:#9a9a9a;font-size:12px;border:0;" );
                body->addWidget ( mark );
                body->addSpacing ( 2 );
                body->addWidget ( name );
                body->addStretch ();
                body->addWidget ( summary );
                connect ( button, &QPushButton::clicked, this, activate );
                cards->addWidget ( button, count / 3, count % 3 );
                ++count;
            };
            if ( browsing )
            {
                struct Recipe
                {
                    QString     name;
                    QString     category;
                    QString     icon;
                    QStringList values;
                };
                for (
                    const auto& recipe : QList<Recipe>{
                        { "复制并新建标签页", "浏览器", "tpl-browser", { "Ctrl+C", "Ctrl+T", "Wait(200)", "Ctrl+V" } },
                        { "新建文档并粘贴", "生产力", "tpl-doc", { "Ctrl+N", "Wait(300)", "Ctrl+V" } },
                        { "全选并复制", "生产力", "tpl-copy", { "Ctrl+A", "Ctrl+C" } },
                        { "保存并关闭标签页", "浏览器", "tpl-save", { "Ctrl+S", "Wait(300)", "Ctrl+W" } },
                        { "重新打开并刷新", "浏览器", "tpl-browser", { "Ctrl+Shift+T", "Wait(200)", "Ctrl+R" } },
                        { "打开命令面板", "开发者", "tpl-code", { "Ctrl+Shift+P" } },
                        { "查找选中文本", "开发者", "tpl-search", { "Ctrl+C", "Ctrl+F", "Ctrl+V" } },
                        { "放大并聚焦查找", "生产力", "tpl-zoom", { "ZoomIn", "Wait(100)", "Ctrl+F" } },
                        { "静音并暂停媒体", "生产力", "tpl-media", { "Mute", "PlayPause" } },
                        { "选择并问 AI",
                            "AI",
                            "tpl-ai",
                            { "Ctrl+C",
                                "Ctrl+T",
                                "Wait(300)",
                                "Text(https://gemini.google.com/)",
                                "Wait(150)",
                                "Enter" } },
                        { "打开 Git 命令",
                            "开发者",
                            "tpl-git",
                            { "Ctrl+Shift+P", "Wait(150)", "Text(Git: Pull)", "Enter" } },
                        { "切换窗口并复制", "生产力", "tpl-win", { "Alt+Tab", "Wait(200)", "Ctrl+C" } }
                    }
                )
                {
                    const auto category = categories->checkedButton ()->text ();
                    if ( category != "全部" && recipe.category != category )
                        continue;
                    card (
                        recipe.name,
                        recipe.category + " · " + recipe.values.join ( "  ›  " ),
                        recipe.icon,
                        [ this, recipe ]
                        {
                            openSmartEditor ();
                            pendingRecipe_ = recipe.values.join ( ';' );
                            recipeButton_->setText ( "添加模板 · " + recipe.name );
                            recipeButton_->setToolTip ( recipe.values.join ( "  ›  " ) );
                            recipeButton_->show ();
                        }
                    );
                }
            }
            else
            {
                for ( int p = 0; p < profile_->count (); ++p )
                {
                    const auto entries = globalBindings ( draft_, profile_->itemData ( p ).toString () );
                    for ( int i = 0; i < trigger_->count (); ++i )
                    {
                        const auto value = entries.value ( trigger_->itemData ( i ).toString () );
                        if ( value.isEmpty () || value == "None" )
                            continue;
                        const auto meta =
                            smartInfo ( profile_->itemData ( p ).toString (), trigger_->itemData ( i ).toString () );
                        const auto title  = meta.value ( "name" ).toString ().trimmed ();
                        const auto tag    = meta.value ( "tag" ).toString ().trimmed ();
                        const auto origin = profile_->itemText ( p ) + " · " + trigger_->itemText ( i );
                        card (
                            title.isEmpty () ? origin : title,
                            ( title.isEmpty () ? QString () : origin + "\n" )
                                + ( tag.isEmpty () ? QString () : tag + " · " )
                                + builtInNames ().value ( value, value ),
                            "global",
                            [ this, p, i ]
                            {
                                profile_->setCurrentIndex ( p );
                                trigger_->setCurrentIndex ( i );
                                openSmartEditor ();
                            }
                        );
                    }
                }
            }
            if ( !count )
                cards->addWidget ( new QLabel ( "没有匹配的操作" ), 0, 0 );
        };
        connect (
            templates,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                refreshSmartCards_ ();
            }
        );
        connect (
            manage,
            &QPushButton::clicked,
            this,
            [ this, categories ]
            {
                categories->buttons ().first ()->setChecked ( true );
                refreshSmartCards_ ();
            }
        );
        connect (
            categories,
            &QButtonGroup::buttonClicked,
            this,
            [ this ]
            {
                refreshSmartCards_ ();
            }
        );
        connect (
            search,
            &QLineEdit::textChanged,
            this,
            [ this ]
            {
                refreshSmartCards_ ();
            }
        );
        return library;
    }
    QWidget* smartPage ()
    {
        smartStack_ = new QStackedWidget;
        smartStack_->addWidget ( smartLibrary () );
        auto* page = new QWidget;
        smartStack_->addWidget ( page );
        auto* center = new QHBoxLayout ( page );
        auto* editor = new QWidget ( page );
        editor->setMaximumWidth ( 500 );
        editor->setSizePolicy ( QSizePolicy::Expanding, QSizePolicy::Expanding );
        center->addStretch ();
        center->addWidget ( editor, 3 );
        center->addStretch ();
        auto* layout = new QVBoxLayout ( editor );
        layout->setContentsMargins ( 0, 12, 0, 12 );
        layout->setSpacing ( 8 );
        layout->addStretch ( 1 );
        auto* meta = new QHBoxLayout;
        smartName_ = new QLineEdit;
        smartName_->setObjectName ( "smartName" );
        smartName_->setMaxLength ( 60 );
        smartTag_ = new QLineEdit;
        smartTag_->setObjectName ( "smartTag" );
        smartTag_->setMaxLength ( 40 );
        meta->addWidget ( new QLabel ( "名称" ) );
        meta->addWidget ( smartName_, 3 );
        meta->addSpacing ( 16 );
        meta->addWidget ( new QLabel ( "标签" ) );
        meta->addWidget ( smartTag_, 2 );
        smartName_->setPlaceholderText ( "为操作命名" );
        smartTag_->setPlaceholderText ( "添加标签" );
        layout->addLayout ( meta );
        layout->addSpacing ( 14 );
        for ( auto* field : { smartName_, smartTag_ } )
            connect (
                field,
                &QLineEdit::textEdited,
                this,
                [ this ]
                {
                    saveSmartInfo ();
                }
            );
        auto* when = new QLabel ( QStringLiteral ( "如果…" ) );
        when->setStyleSheet ( "font-size:20px;font-weight:700;padding:10px 20px;" );
        layout->addWidget ( when );
        auto* form = new QFormLayout;
        smartForm_ = form;
        trigger_   = new ChoiceBox ( page );
        trigger_->setObjectName ( QStringLiteral ( "smartTrigger" ) );
        const QList<QPair<QString, QString>> triggers{
            { QStringLiteral ( "中键" ), QStringLiteral ( "0052" ) },
            { QStringLiteral ( "后退按钮" ), QStringLiteral ( "0053" ) },
            { QStringLiteral ( "前进按钮" ), QStringLiteral ( "0056" ) },
            { QStringLiteral ( "顶部按钮" ), QStringLiteral ( "00c4" ) },
            { QStringLiteral ( "拇指按钮 · 单击" ), QStringLiteral ( "00c3" ) },
            { QStringLiteral ( "手势 · 向左" ), QStringLiteral ( "00c3.left" ) },
            { QStringLiteral ( "手势 · 向右" ), QStringLiteral ( "00c3.right" ) },
            { "手势 · 向上", "00c3.up" },
            { "手势 · 向下", "00c3.down" },
            { "拇指滚轮 · 向左", "thumb.left" },
            { "拇指滚轮 · 向右", "thumb.right" },
            { QStringLiteral ( "全局快捷键" ), QStringLiteral ( "hotkey" ) }
        };
        for ( const auto& pair : triggers )
            trigger_->addItem ( pair.first, pair.second );
        form->addRow ( QStringLiteral ( "触发器" ), trigger_ );
        hotkey_ = new QKeySequenceEdit ( page );
        hotkey_->setObjectName ( QStringLiteral ( "smartHotkey" ) );
        hotkey_->setKeySequence ( QKeySequence ( QStringLiteral ( "Ctrl+Shift+F10" ) ) );
        hotkey_->setEnabled ( false );
        form->addRow ( QStringLiteral ( "快捷键" ), hotkey_ );
        form->setRowVisible ( hotkey_, false );
        layout->addLayout ( form );
        recipeButton_ = new QPushButton;
        recipeButton_->hide ();
        layout->addWidget ( recipeButton_ );
        connect (
            recipeButton_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( pendingRecipe_.isEmpty () || smartKey ().isEmpty () )
                    return;
                const auto before   = smartSequence ();
                const auto sequence = before == "None" ? pendingRecipe_ : before + ";" + pendingRecipe_;
                draft_              = replaceGlobalBinding ( draft_, smartKey (), sequence, smartSection () );
                recipeButton_->hide ();
                pendingRecipe_.clear ();
                setEditors ( draft_ );
                scheduleSave ();
            }
        );
        connect (
            smartStack_,
            &QStackedWidget::currentChanged,
            this,
            [ this ]
            {
                recipeButton_->hide ();
                pendingRecipe_.clear ();
            }
        );
        auto* then = new QLabel ( QStringLiteral ( "那么…" ) );
        then->setStyleSheet ( "font-size:20px;font-weight:700;padding:10px 20px;" );
        layout->addWidget ( then );
        steps_ = new StepTable ( page );
        steps_->setObjectName ( QStringLiteral ( "smartSteps" ) );
        auto* numbers = new StepNumbers ( steps_ );
        steps_->setVerticalHeader ( numbers );
        numbers->reorder = [ this ] ( int from, int to )
        {
            steps_->selectRow ( from );
            const int direction = to > from ? 1 : -1;
            for ( int i = from; i != to; i += direction )
                moveStep ( direction );
        };
        steps_->setShowGrid ( false );
        steps_->setFrameShape ( QFrame::NoFrame );
        steps_->horizontalHeader ()->hide ();
        steps_->setStyleSheet (
            "QTableWidget{background:#101010;border:1px solid "
            "#343434;border-radius:8px;selection-background-color:#163531;} QHeaderView{background:#101010;} "
            "QTableWidget QLineEdit,QTableWidget QComboBox{background:#101010;border:1px solid "
            "transparent;border-radius:6px;padding:8px;} QTableWidget QComboBox{padding-right:30px;} QTableWidget "
            "QComboBox:hover{background:#292929;} QTableWidget QLineEdit:focus,QTableWidget "
            "QComboBox:focus{border-color:#00d8c6;} QTableWidget "
            "QPushButton{background:transparent;border:0;font-size:20px;} QTableWidget "
            "QPushButton:hover{color:#00d8c6;}"
        );
        steps_->setHorizontalHeaderLabels ( { QStringLiteral ( "Then" ), QStringLiteral ( "Value" ) } );
        steps_->horizontalHeader ()->setSectionResizeMode ( 0, QHeaderView::ResizeToContents );
        steps_->horizontalHeader ()->setSectionResizeMode ( 1, QHeaderView::Stretch );
        steps_->horizontalHeader ()->setSectionResizeMode ( 2, QHeaderView::Fixed );
        steps_->setColumnWidth ( 2, 55 );
        steps_->setSelectionBehavior ( QAbstractItemView::SelectRows );
        layout->addWidget ( steps_, 4 );
        auto fitSteps = [ this ]
        {
            steps_->setMaximumHeight ( 2 + 56 * std::clamp ( steps_->rowCount (), 1, 6 ) );
        };
        connect ( steps_->model (), &QAbstractItemModel::rowsInserted, this, fitSteps );
        connect ( steps_->model (), &QAbstractItemModel::rowsRemoved, this, fitSteps );
        fitSteps ();
        auto* buttons = new QHBoxLayout;
        auto* add     = new QPushButton ( QStringLiteral ( "＋ 添加操作" ), page );
        add->setObjectName ( QStringLiteral ( "addStep" ) );
        auto* up = new QPushButton ( QStringLiteral ( "上移" ), page );
        up->setObjectName ( QStringLiteral ( "stepUp" ) );
        auto* down = new QPushButton ( QStringLiteral ( "下移" ), page );
        down->setObjectName ( QStringLiteral ( "stepDown" ) );
        auto* play = new QPushButton ( QStringLiteral ( "试试看" ), page );
        play->setObjectName ( QStringLiteral ( "trySequence" ) );
        add->setStyleSheet (
            "text-align:left;padding:14px 20px;background:#101010;border:1px solid #343434;border-radius:8px;"
        );
        layout->addWidget ( add );
        play->setCursor ( Qt::PointingHandCursor );
        play->setStyleSheet (
            "QPushButton{background:#00ead0;color:#000000;border:0;border-radius:6px;padding:11px "
            "28px;font-weight:600;}QPushButton:hover{background:#03dbc3;}"
        );
        buttons->addWidget ( up );
        buttons->addWidget ( down );
        buttons->addStretch ();
        buttons->addWidget ( play );
        layout->addLayout ( buttons );
        auto* help = new QLabel ( QStringLiteral ( "更改自动保存并生效。" ), page );
        help->setStyleSheet ( "color:#aaa;font-size:13px;padding-top:6px;" );
        help->setWordWrap ( true );
        layout->addWidget ( help );
        layout->addStretch ( 1 );
        connect (
            trigger_,
            &QComboBox::currentIndexChanged,
            this,
            [ this ]
            {
                if ( !loading_ )
                    loadSmart ();
            }
        );
        connect (
            hotkey_,
            &QKeySequenceEdit::keySequenceChanged,
            this,
            [ this ]
            {
                if ( !loading_ )
                    loadSmart ();
            }
        );
        connect (
            add,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                addStep ( QStringLiteral ( "Wait" ), QStringLiteral ( "100" ) );
                steps_->selectRow ( steps_->rowCount () - 1 );
                updateSmart ();
            }
        );
        connect (
            up,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                moveStep ( -1 );
            }
        );
        connect (
            down,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                moveStep ( 1 );
            }
        );
        connect (
            play,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                playSequence ( smartSequence () );
            }
        );
        return smartStack_;
    }

    void addStep ( const QString& type, const QString& value )
    {
        const int row = steps_->rowCount ();
        steps_->insertRow ( row );
        auto* choice = new ChoiceBox ( steps_ );
        for (
            const auto& pair : QList<QPair<QString, QString>>{
                { QStringLiteral ( "键盘快捷键" ), "Shortcut" },
                { QStringLiteral ( "等待" ), "Wait" },
                { QStringLiteral ( "输入文本" ), "Text" },
                { QStringLiteral ( "打开文件或网址" ), "Open" },
                { QStringLiteral ( "系统操作" ), "Built-in" }
            }
        )
            choice->addItem ( pair.first, pair.second );
        choice->setCurrentIndex ( choice->findData ( type ) );
        steps_->setCellWidget ( row, 0, choice );
        auto* input = new QLineEdit (
            type == QStringLiteral ( "Built-in" ) ? builtInNames ().value ( value, value ) : value,
            steps_
        );
        steps_->setCellWidget ( row, 1, input );
        input->setPlaceholderText (
            type == QStringLiteral ( "Wait" ) ? QStringLiteral ( "毫秒，例如 400" ) : QStringLiteral ( "操作内容" )
        );
        steps_->setRowHeight ( row, 56 );
        auto* remove = new QPushButton ( QStringLiteral ( "×" ), steps_ );
        remove->setAccessibleName ( QStringLiteral ( "移除此操作" ) );
        remove->setToolTip ( remove->accessibleName () );
        steps_->setCellWidget ( row, 2, remove );
        connect (
            remove,
            &QPushButton::clicked,
            this,
            [ this, remove ]
            {
                for ( int i = 0; i < steps_->rowCount (); ++i )
                    if ( steps_->cellWidget ( i, 2 ) == remove )
                    {
                        steps_->removeRow ( i );
                        updateSmart ();
                        break;
                    }
            }
        );
        connect (
            input,
            &QLineEdit::textEdited,
            this,
            [ this ]
            {
                updateSmart ();
            }
        );
        connect (
            choice,
            &QComboBox::currentIndexChanged,
            this,
            [ this, input, choice ] ( int )
            {
                const auto type = choice->currentData ().toString ();
                input->setPlaceholderText (
                    type == QStringLiteral ( "Wait" )       ? QStringLiteral ( "毫秒，例如 400" )
                    : type == QStringLiteral ( "Text" )     ? QStringLiteral ( "要粘贴的文本" )
                    : type == QStringLiteral ( "Open" )     ? QStringLiteral ( "文件路径或网址" )
                    : type == QStringLiteral ( "Shortcut" ) ? QStringLiteral ( "Ctrl+C、Super+Tab…" )
                                                            : QStringLiteral ( "VolumeUp、Mute、Ring…" )
                );
                updateSmart ();
            }
        );
    }

    QString smartSequence () const
    {
        QStringList result;
        for ( int row = 0; row < steps_->rowCount (); ++row )
        {
            const auto type  = static_cast<QComboBox*> ( steps_->cellWidget ( row, 0 ) )->currentData ().toString ();
            auto       value = static_cast<QLineEdit*> ( steps_->cellWidget ( row, 1 ) )->text ();
            if ( type == QStringLiteral ( "Text" ) )
            {
                QString encoded;
                for ( const auto unit : value )
                    encoded += QStringLiteral ( "%1" )
                                   .arg ( static_cast<unsigned> ( unit.unicode () ), 4, 16, QLatin1Char ( '0' ) );
                value = QStringLiteral ( "TextHex(" ) + encoded + ')';
            }
            else if ( type == QStringLiteral ( "Wait" ) || type == QStringLiteral ( "Open" ) )
                value = type + '(' + value + ')';
            else if ( type == QStringLiteral ( "Shortcut" ) )
                value = loo_ui::platform::actionShortcut ( value );
            else if ( type == QStringLiteral ( "Built-in" ) )
                value = builtInCode ( value );
            result.push_back ( value );
        }
        return result.isEmpty () ? QStringLiteral ( "None" ) : result.join ( ';' );
    }

    void loadSmart ()
    {
        const bool previous = loading_;
        loading_            = true;
        const auto info     = smartInfo ( smartSection (), smartKey () );
        smartName_->setText ( info.value ( "name" ).toString () );
        smartTag_->setText ( info.value ( "tag" ).toString () );
        hotkey_->setEnabled ( trigger_->currentData ().toString () == QStringLiteral ( "hotkey" ) );
        smartForm_->setRowVisible ( hotkey_, hotkey_->isEnabled () );
        auto entries  = globalBindings ( draft_, smartSection () );
        auto sequence = entries.value ( smartKey ().toLower () );
        if ( sequence.isEmpty () && smartSection () != QStringLiteral ( "hotkeys" ) )
            sequence = globalBindings ( draft_ ).value ( smartKey ().toLower () );
        steps_->setRowCount ( 0 );
        for ( const auto& action : splitActions ( sequence ) )
        {
            const auto trimmed = action.trimmed ();
            if ( trimmed == QStringLiteral ( "None" ) )
                continue;
            const auto open = trimmed.indexOf ( '(' );
            if ( trimmed.startsWith ( QStringLiteral ( "TextHex(" ) ) && trimmed.endsWith ( ')' ) )
            {
                const auto hex = trimmed.mid ( 8, trimmed.size () - 9 );
                QString    decoded;
                for ( int i = 0; i + 3 < hex.size (); i += 4 )
                    decoded += QChar ( hex.mid ( i, 4 ).toUShort ( nullptr, 16 ) );
                addStep ( QStringLiteral ( "Text" ), decoded );
            }
            else if (
                open > 0 && trimmed.endsWith ( ')' )
                && ( trimmed.startsWith ( QStringLiteral ( "Wait(" ) )
                     || trimmed.startsWith ( QStringLiteral ( "Text(" ) )
                     || trimmed.startsWith ( QStringLiteral ( "Open(" ) ) )
            )
                addStep ( trimmed.left ( open ), trimmed.mid ( open + 1, trimmed.size () - open - 2 ) );
            else
                addStep (
                    trimmed.contains ( '+' ) ? QStringLiteral ( "Shortcut" ) : QStringLiteral ( "Built-in" ),
                    trimmed
                );
        }
        loading_ = previous;
    }

    void updateSmart ()
    {
        if ( loading_ || smartKey ().isEmpty () )
            return;
        draft_ = replaceGlobalBinding ( draft_, smartKey (), smartSequence (), smartSection () );
        const QSignalBlocker block ( advanced_ );
        advanced_->setPlainText ( draft_ );
        scheduleSave ();
    }

    void moveStep ( int offset )
    {
        const int row = steps_->currentRow (), target = row + offset;
        if ( row < 0 || target < 0 || target >= steps_->rowCount () )
            return;
        auto*      type       = static_cast<QComboBox*> ( steps_->cellWidget ( row, 0 ) );
        auto*      value      = static_cast<QLineEdit*> ( steps_->cellWidget ( row, 1 ) );
        auto*      otherType  = static_cast<QComboBox*> ( steps_->cellWidget ( target, 0 ) );
        auto*      otherValue = static_cast<QLineEdit*> ( steps_->cellWidget ( target, 1 ) );
        const auto savedType = type->currentData ().toString (), savedValue = value->text ();
        loading_ = true;
        type->setCurrentIndex ( type->findData ( otherType->currentData () ) );
        value->setText ( otherValue->text () );
        otherType->setCurrentIndex ( otherType->findData ( savedType ) );
        otherValue->setText ( savedValue );
        loading_ = false;
        steps_->selectRow ( target );
        updateSmart ();
    }

    void playSequence ( const QString& sequence )
    {
        auto file = std::make_shared<QTemporaryFile> ();
        if ( !file->open () )
        {
            message ( QStringLiteral ( "Could not create action preview file." ), true );
            return;
        }
        const auto bytes = ( QStringLiteral ( "[hotkeys]\nCtrl+Alt+F10 = " ) + sequence + '\n' ).toUtf8 ();
        if ( file->write ( bytes ) != bytes.size () || !file->flush () )
        {
            message ( QStringLiteral ( "Could not write action preview." ), true );
            return;
        }
        const auto path = file->fileName ();
        file->close ();
        submit (
            { QStringLiteral ( "check-actions" ),
                { QStringLiteral ( "check-actions" ), path },
                [ this, file, path ] ( bool ok, const QString&, const QString& error )
                {
                    if ( !ok )
                    {
                        message ( error, true );
                        return;
                    }
                    submit (
                        { QStringLiteral ( "play-actions" ),
                            { QStringLiteral ( "play-actions" ), path },
                            [ this, file ] ( bool ok, const QString& output, const QString& error )
                            {
                                if ( !ok )
                                {
                                    message ( error, true );
                                    return;
                                }
                                const auto result  = QJsonDocument::fromJson ( output.toUtf8 () ).object ();
                                const auto outcome = loo_ui::platform::playbackResult ( ok, result );
                                if ( outcome == loo_ui::platform::PlaybackResult::Failed )
                                {
                                    message (
                                        QStringLiteral (
                                            "The backend did not confirm accepting this action sequence."
                                        ),
                                        true
                                    );
                                    return;
                                }
                                if ( outcome == loo_ui::platform::PlaybackResult::Attempted )
                                    message ( QStringLiteral ( "已尝试执行动作；目标窗口是否收到输入尚未确认。" ) );
                                else if ( outcome == loo_ui::platform::PlaybackResult::Completed )
                                    message ( QStringLiteral ( "Action sequence completed." ) );
                                else
                                    message ( QStringLiteral (
                                        "Action #%1 queued. Execution has not been confirmed; check backend action "
                                        "status."
                                    )
                                            .arg ( result.value ( QStringLiteral ( "action_id" ) ).toInt () ) );
                            } }
                    );
                } }
        );
    }

    QWidget* ringPage ()
    {
        auto* page   = new QWidget;
        auto* layout = new QVBoxLayout ( page );
        layout->setContentsMargins ( 48, 28, 48, 28 );
        layout->setSpacing ( 14 );
        auto* text = new QLabel (
            QStringLiteral (
                "Actions Ring 可打开原生径向菜单。使用鼠标、数字键或方向键与 Enter 选择操作。\n"
                "文件夹会打开子菜单；按 Escape 返回或关闭。可将 Ring 分配给任意按键或 Smart Actions。"
            ),
            page
        );
        text->setWordWrap ( true );
        text->setStyleSheet ( QStringLiteral ( "color:#d0d0d0;font-size:14px;line-height:1.45;" ) );
        layout->addWidget ( text );
        auto* actionsRow = new QHBoxLayout;
        actionsRow->setSpacing ( 10 );
        auto* preview = new QPushButton ( QStringLiteral ( "打开 Actions Ring" ), page );
        preview->setObjectName ( QStringLiteral ( "previewRing" ) );
        preview->setCursor ( Qt::PointingHandCursor );
        preview->setStyleSheet ( QStringLiteral (
            "QPushButton{background:#00ead0;color:#000000;border:0;border-radius:6px;padding:9px "
            "20px;font-weight:600;}QPushButton:hover{background:#03dbc3;}"
        ) );
        auto* defaults = new QPushButton ( QStringLiteral ( "创建默认 Ring" ), page );
        defaults->setObjectName ( QStringLiteral ( "defaultRing" ) );
        defaults->setCursor ( Qt::PointingHandCursor );
        actionsRow->addWidget ( preview );
        actionsRow->addWidget ( defaults );
        actionsRow->addStretch ();
        layout->addLayout ( actionsRow );
        connect (
            defaults,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !loo_ui::readRing ( draft_ ).isEmpty () )
                {
                    message ( QStringLiteral ( "已存在 Ring 配置，已保留现有项目。" ) );
                    return;
                }
                draft_ += QStringLiteral (
                              "\n[ring]\nPlay / Pause = PlayPause\nMedia = Folder(Media)\nMute = Mute\nShow Desktop = "
                          )
                        + loo_ui::platform::actionShortcut ( QStringLiteral ( "Super+D" ) )
                        + QStringLiteral ( "\n[ring/Media]\nPrevious Track = PreviousTrack\nNext Track = NextTrack\n" );
                setEditors ( draft_ );
                scheduleSave ();
            }
        );
        connect (
            preview,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                auto* ring = new loo_ui::RingDialog ( loo_ui::readRing ( draft_ ), this );
                ring->setAttribute ( Qt::WA_DeleteOnClose );
                ring->selected = [ this ] ( const QString& action )
                {
                    playSequence ( action );
                };
                ring->show ();
                ring->activateWindow ();
            }
        );
        layout->addSpacing ( 18 );
        ringPreview_ = new RingPreviewWidget ( page );
        layout->addWidget ( ringPreview_, 0, Qt::AlignHCenter );
        updateRingPreview ();
        layout->addStretch ();
        return page;
    }

    void updateRingPreview ()
    {
        if ( !ringPreview_ )
            return;
        const auto        items = loo_ui::readRing ( draft_ ).value ( QStringLiteral ( "ring" ) );
        const QStringList defaults{
            QStringLiteral ( "播放 / 暂停" ),
            QStringLiteral ( "媒体控制" ),
            QStringLiteral ( "静音" ),
            QStringLiteral ( "显示桌面" ),
            QStringLiteral ( "任务视图" ),
            QStringLiteral ( "屏幕截图" ),
            QStringLiteral ( "复制" ),
            QStringLiteral ( "粘贴" )
        };
        QStringList labels;
        if ( items.isEmpty () )
        {
            labels = defaults;
        }
        else
        {
            for ( const auto& entry : items )
            {
                if ( labels.size () >= 8 )
                    break;
                labels.append ( entry.label );
            }
            for ( int i = labels.size (); i < 8; ++i )
                labels.append ( defaults[ i ] );
        }
        ringPreview_->setLabels ( labels );
    }

    QWidget* advancedPage ()
    {
        auto* page   = new QWidget;
        auto* layout = new QVBoxLayout ( page );
        layout->setContentsMargins ( 48, 24, 48, 24 );
        layout->setSpacing ( 10 );
        auto* path = new QLabel ( QStringLiteral ( "配置文件：" ) + config_, page );
        path->setWordWrap ( true );
        path->setStyleSheet ( QStringLiteral ( "color:#b0b0b0;font-size:13px;" ) );
        path->setTextInteractionFlags ( Qt::TextSelectableByMouse );
        layout->addWidget ( path );
        advanced_ = new QPlainTextEdit ( page );
        advanced_->setStyleSheet ( QStringLiteral (
            "QPlainTextEdit{background:#111414;border:1px solid "
            "#333333;border-radius:6px;padding:10px;font-family:monospace;font-size:13px;}"
        ) );
        layout->addWidget ( advanced_, 1 );
        connect (
            advanced_,
            &QPlainTextEdit::textChanged,
            this,
            [ this ]
            {
                if ( loading_ )
                    return;
                draft_ = advanced_->toPlainText ();
                scheduleSave ();
            }
        );
        auto* hint = new QLabel ( QStringLiteral ( "校验失败时保留上一次生效的配置。" ), page );
        hint->setStyleSheet ( QStringLiteral ( "color:#9a9a9a;font-size:12px;" ) );
        layout->addWidget ( hint );
        return page;
    }

    void setEditors ( const QString& text, bool updateSteps = true )
    {
        loading_ = true;
        if ( advanced_->toPlainText () != text )
            advanced_->setPlainText ( text );
        const auto sectionMeta = readSectionMeta ( text );
        savedAppTitles_.clear ();
        savedAppRemarks_.clear ();
        for ( auto it = sectionMeta.cbegin (); it != sectionMeta.cend (); ++it )
        {
            if ( !it.value ().title.isEmpty () )
                savedAppTitles_.insert ( it.key (), it.value ().title );
            if ( !it.value ().note.isEmpty () )
                savedAppRemarks_.insert ( it.key (), it.value ().note );
        }
        for ( const auto& raw : text.split ( '\n' ) )
        {
            const auto line = raw.trimmed ();
            if ( !line.startsWith ( '[' ) || !line.endsWith ( ']' ) )
                continue;
            const auto name = line.mid ( 1, line.size () - 2 ).toLower ();
            if ( name == QStringLiteral ( "hotkeys" ) || name == QStringLiteral ( "ring" )
                 || name.startsWith ( QStringLiteral ( "ring/" ) ) )
                continue;
            if ( profile_->findData ( name ) < 0 )
                profile_->addItem ( effectiveTitle ( name ), name );
        }
        for ( int i = 1; i < profile_->count (); ++i )
        {
            profile_->setItemText ( i, effectiveTitle ( profile_->itemData ( i ).toString () ) );
        }
        auto entries = globalBindings ( text );
        thumbSpeed_->setValue ( entries.value ( "thumb.speed", "100" ).toInt () );
        const auto overrides = globalBindings ( text, profile_->currentData ().toString () );
        for ( auto it = overrides.cbegin (); it != overrides.cend (); ++it )
            entries[ it.key () ] = it.value ();
        for ( auto it = bindings_.cbegin (); it != bindings_.cend (); ++it )
        {
            const auto value = entries.value ( it.key () );
            int        index = it.value ()->findData ( value );
            if ( index < 0 && value == "Lock" )
            {
                it.value ()->addItem ( QStringLiteral ( "锁定" ), value );
                index = it.value ()->count () - 1;
            }
            if ( index >= 0 )
                it.value ()->setCurrentIndex ( index );
            else
                it.value ()->setEditText ( value );
        }
        if ( updateSteps && smartStack_ && smartStack_->currentIndex () == 1 )
            loadSmart ();
        updateRingPreview ();
        loading_ = false;
        syncCanvases ();
    }

    void message ( const QString& text, bool error = false )
    {
        status_->setText ( text );
        status_->setStyleSheet (
            error ? QStringLiteral ( "color:#ffb4a9;font-size:13px;" )
                  : QStringLiteral ( "color:#a5e6dd;font-size:13px;" )
        );
        status_->setVisible ( error && !text.isEmpty () );
    }

    void submit ( Task task )
    {
        if ( !runtime_ )
            return;
        for ( auto& queued : tasks_ )
        {
            if ( queued.key == task.key )
            {
                queued = std::move ( task );
                return;
            }
        }
        tasks_.push_back ( std::move ( task ) );
        nextTask ();
    }

    void nextTask ()
    {
        if ( active_ || tasks_.empty () )
            return;
        active_ = std::move ( tasks_.front () );
        tasks_.pop_front ();
        timedOut_ = false;
        process_->setProgram ( cli_ );
        process_->setArguments ( active_->arguments );
        process_->start ();
        processTimer_.start ();
    }

    void finishTask ( bool ok )
    {
        if ( !active_ )
            return;
        processTimer_.stop ();
        const auto output = QString::fromUtf8 ( process_->readAllStandardOutput () ).trimmed ();
        auto       error  = QString::fromUtf8 ( process_->readAllStandardError () ).trimmed ();
        if ( !ok && error.isEmpty () )
            error = timedOut_ ? QStringLiteral ( "Mouse command timed out." ) : process_->errorString ();
        auto task = std::move ( *active_ );
        active_.reset ();
        if ( task.done )
            task.done ( ok, output, error );
        QTimer::singleShot (
            0,
            this,
            [ this ]
            {
                nextTask ();
            }
        );
    }

    void refreshAll ()
    {
        submit (
            { QStringLiteral ( "status" ),
                { QStringLiteral ( "status-json" ) },
                [ this ] ( bool ok, const QString& output, const QString& error )
                {
                    QJsonParseError parse{};
                    const auto      document = QJsonDocument::fromJson ( output.toUtf8 (), &parse );
                    if ( ok && parse.error == QJsonParseError::NoError && document.isObject () )
                        applyStatus ( document.object () );
                    else
                    {
                        confirmedSettings_ = {};
                        dpi_->hide ();
                        dpiUnavailable_->show ();
                        updatePointerSummary ();
                        device_->setText ( QStringLiteral ( "设备未连接" ) );
                        static_cast<BatteryBadge*> ( battery_ )->setBatteryLevel ( std::nullopt, false, false );
                        static_cast<BatteryBadge*> ( findChild<QLabel*> ( "homeBattery" ) )
                            ->setBatteryLevel ( std::nullopt, false, false );
                        thumbInvertSupported_ = false;
                        dpi_->setEnabled ( false );
                        syncSpeedView ();
                        slider_->setEnabled ( false );
                        shiftToggle_->setEnabled ( false );
                        shiftControl_->hide ();
                        direction_->setEnabled ( false );
                        for ( auto* check : checks_ )
                            check->setEnabled ( false );
                        message (
                            error.isEmpty () ? QStringLiteral ( "Invalid device status response." ) : error,
                            true
                        );
#ifdef Q_OS_LINUX
                        lastDeviceSummary_ = QStringLiteral ( "设备未连接" );
                        updateTraySummary ();
#endif
                    }
                } }
        );
        refreshAgent ();
    }

    void refreshAgent ()
    {
        submit (
            { QStringLiteral ( "agent" ),
                { QStringLiteral ( "agent-status" ) },
                [ this ] ( bool ok, const QString& output, const QString& error )
                {
                    QJsonParseError parse{};
                    const auto      document = QJsonDocument::fromJson ( output.toUtf8 (), &parse );
                    if ( !ok || parse.error != QJsonParseError::NoError || !document.isObject () )
                    {
                        agent_->setText ( QStringLiteral ( "无法获取后台状态" ) );
                        message (
                            error.isEmpty () ? QStringLiteral ( "Invalid backend status response." ) : error,
                            true
                        );
                        return;
                    }
                    const bool running = document.object ().value ( QStringLiteral ( "native" ) ).toBool ();
                    backendRunning_    = running;
                    updateThumbInvert ();
                    agent_->setText ( running ? QStringLiteral ( "后台运行中" ) : QStringLiteral ( "后台已停止" ) );
                    start_->setEnabled ( !running );
                    stop_->setEnabled ( running );
                    updateTraySummary ();
#ifdef Q_OS_WIN
                    if ( startOnLogin_ )
                    {
                        startOnLogin_ = false;
                        if ( !running )
                            startBackend ();
                    }
#endif
                } }
        );
    }

    void setSetting ( const QString& setting, int value )
    {
        if ( loading_ )
            return;
        submit (
            { QStringLiteral ( "set:" ) + setting,
                { QStringLiteral ( "set" ), setting, QString::number ( value ) },
                [ this, setting, value ] ( bool ok, const QString&, const QString& error )
                {
                    message ( ok ? QStringLiteral ( "已应用并核对设备设置。" ) : error, !ok );
#ifdef Q_OS_LINUX
                    if ( ok )
                    {
                        if ( setting == QStringLiteral ( "dpi" ) )
                        {
                            notifyHud (
                                QStringLiteral ( "指针灵敏度已调整" ),
                                QStringLiteral ( "%1 DPI" ).arg ( value )
                            );
                        }
                        else if ( setting == QStringLiteral ( "smartshift" ) )
                        {
                            notifyHud (
                                QStringLiteral ( "SmartShift 模式" ),
                                value > 0 ? QStringLiteral ( "自动切换阈值: %1" ).arg ( value )
                                          : QStringLiteral ( "已关闭 SmartShift" )
                            );
                        }
                        else if ( setting == QStringLiteral ( "ratchet" ) )
                        {
                            notifyHud (
                                QStringLiteral ( "滚轮模式已切换" ),
                                value ? QStringLiteral ( "逐行模式 (Ratchet)" )
                                      : QStringLiteral ( "自由滚动 (Free-Spin)" )
                            );
                        }
                    }
#endif
                    if ( ok )
                    {
                        confirmedSettings_.insert ( setting, value );
                        updatePointerSummary ();
                    }
                    refreshAll ();
                } }
        );
    }

    void updateThumbInvert ()
    {
        auto* check = checks_.value ( QStringLiteral ( "thumb-invert" ) );
        check->setEnabled ( thumbInvertSupported_ && loo_ui::platform::canSetThumbInvert ( backendRunning_ ) );
    }

    void scheduleSave ( bool discrete = false )
    {
        ++revision_;
        if ( !runtime_ )
            return;
        message ( QStringLiteral ( "正在校验配置…" ) );
        saveTimer_.start ( discrete ? 0 : 350 );
    }

    void validateDraft ( bool start )
    {
        if ( !runtime_ )
            return;
        auto candidate = std::make_shared<QTemporaryFile> (
            QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/.mapping-XXXXXX.ini" )
        );
        if ( !candidate->open () )
        {
            message ( QStringLiteral ( "Cannot create temporary configuration." ), true );
            return;
        }
        const auto bytes = draft_.toUtf8 ();
        if ( candidate->write ( bytes ) != bytes.size () || !candidate->flush () )
        {
            message ( QStringLiteral ( "Cannot write temporary configuration." ), true );
            return;
        }
        const auto path = candidate->fileName ();
        candidate->close ();
        const auto revision = revision_;
        submit (
            { QStringLiteral ( "validate" ),
                { QStringLiteral ( "check-config" ), path },
                [ this, candidate, bytes, revision, start ] ( bool ok, const QString&, const QString& error )
                {
                    if ( revision != revision_ )
                        return;
                    if ( !ok )
                    {
                        message ( error, true );
                        return;
                    }
                    if ( !writeFile ( config_, bytes ) )
                    {
                        message ( QStringLiteral ( "Cannot save configuration." ), true );
                        return;
                    }
                    setEditors ( QString::fromUtf8 ( bytes ), false );
                    if ( start )
                    {
                        startBackend ();
                        return;
                    }
                    if ( !backendRunning_ )
                    {
                        message ( QStringLiteral ( "已保存。启动后台后映射生效。" ) );
                        return;
                    }
                    submit (
                        { QStringLiteral ( "reload" ),
                            { QStringLiteral ( "reload" ), config_ },
                            [ this ] ( bool ok, const QString& output, const QString& error )
                            {
                                const auto outcome = loo_ui::platform::reloadResult (
                                    ok,
                                    QJsonDocument::fromJson ( output.toUtf8 () ).object ()
                                );
                                message (
                                    outcome == loo_ui::platform::ReloadResult::Applied
                                        ? QStringLiteral ( "已保存，后台已确认应用。" )
                                    : outcome == loo_ui::platform::ReloadResult::Notified
                                        ? QStringLiteral ( "已保存并通知后台重载，尚未收到应用确认。" )
                                        : QStringLiteral ( "已保存，但重载失败：" ) + error,
                                    outcome == loo_ui::platform::ReloadResult::Rejected
                                );
                            } }
                    );
                } }
        );
    }

    void startBackend ()
    {
        QProcess daemon;
        loo_ui::platform::prepareProcess ( daemon );
        daemon.setProgram ( cli_ );
        daemon.setArguments ( loo_ui::platform::startArguments ( config_ ) );
        daemon.setWorkingDirectory ( QFileInfo ( config_ ).absolutePath () );
        daemon.setStandardInputFile ( QProcess::nullDevice () );
        daemon.setStandardOutputFile (
            QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/agent.log" ),
            QIODevice::Append
        );
        daemon.setStandardErrorFile (
            QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/agent.log" ),
            QIODevice::Append
        );
        if ( !daemon.startDetached () )
        {
            message ( QStringLiteral ( "Could not launch mouse backend." ), true );
            return;
        }
        start_->setEnabled ( false );
        message ( QStringLiteral (
            "Backend process launched. Check device status and agent.log if input mappings do not activate."
        ) );
        QTimer::singleShot (
            1000,
            this,
            [ this ]
            {
                refreshAgent ();
            }
        );
    }

    QString            config_, cli_, draft_;
    QJsonObject        confirmedSettings_;
    bool               runtime_ = true, loading_ = false, timedOut_ = false;
    bool               backendRunning_ = false, thumbInvertSupported_ = false;
    unsigned           revision_ = 0;
    QLabel *           device_{}, *serialLabel_{}, *firmwareLabel_{}, *agent_{}, *status_{}, *battery_{};
    RingPreviewWidget* ringPreview_{};
    Toggle*            autostartToggle_{};
    QComboBox*         logLevelCombo_{};
    QHBoxLayout*       profileBar_{};
    QStringList        profileSignature_;
    QWidget *addAppDrawer_{}, *navigation_{}, *profileHost_{}, *headerInset_{}, *titleBar_{}, *rightDrawerHost_{};
    QStackedWidget*                        rightDrawerStack_{};
    QListWidget*                           appPickerList_{};
    bool                                   addAppDrawerOpen_{ false };
    bool                                   appsScanned_{ false };
    QList<loo_ui::platform::DiscoveredApp> cachedApps_;
    QMap<QString, QString>                 discoveredAppPaths_;
    QMap<QString, QString>                 discoveredAppTitles_;
    QMap<QString, QString>                 discoveredAppRemarks_;
    QMap<QString, QString>                 savedAppTitles_;
    QMap<QString, QString>                 savedAppRemarks_;
#ifndef Q_OS_LINUX
    loo_flow::Controller winFlow_;
#endif
    QLabel*                   heading_{};
    QTabWidget*               pages_{};
    loo_ui::DeviceCanvas *    buttonCanvas_{}, *pointerCanvas_{};
    QSpinBox*                 dpi_{};
    QSlider*                  smartShift_{};
    QCheckBox*                shiftToggle_{};
    QWidget *                 direction_{}, *shiftControl_{};
    QRadioButton *            standard_{}, *inverted_{};
    std::optional<unsigned>   savedSensitivity_;
    QSlider *                 slider_{}, *thumbSpeed_{};
    QLabel *                  dpiUnavailable_{}, *dpiUnit_{}, *dpiPercent_{};
    Toggle*                   extended_{};
    QPlainTextEdit*           advanced_{};
    QPushButton *             start_{}, *stop_{};
    QComboBox *               profile_{}, *trigger_{};
    QLineEdit*                profileName_{};
    QLineEdit*                profileNote_{};
    QKeySequenceEdit*         hotkey_{};
    QFormLayout*              smartForm_{};
    QLineEdit *               smartName_{}, *smartTag_{};
    QStackedWidget*           smartStack_{};
    QWidget*                  smartTools_{};
    QPushButton*              recipeButton_{};
    QString                   pendingRecipe_;
    bool                      smartFromButton_{};
    std::function<void ()>    refreshSmartCards_;
    QTableWidget*             steps_{};
    QMap<QString, QCheckBox*> checks_;
    QMap<QString, QComboBox*> bindings_;
    QList<int>                dpiChoices_;
    QProcess*                 process_{};
    QTimer                    saveTimer_, processTimer_;
    std::deque<Task>          tasks_;
    std::optional<Task>       active_;
#ifdef Q_OS_LINUX
    void notifyHud ( const QString& summary, const QString& body )
    {
        if ( !runtime_ )
            return;
        loo_ui::linux_panel::sendHudNotification ( summary, body, tray_, prefs_.hud_notifications );
    }
    void saveLinuxPrefs ()
    {
        if ( !runtime_ )
            return;
        loo_linux::save_ui_prefs ( loo_linux::ui_prefs_path_for ( config_.toStdString () ), prefs_ );
    }
#endif
#ifdef Q_OS_WIN
    bool startOnLogin_{};
#endif
    QSystemTrayIcon* tray_{};
    QAction *        trayStatusAction_{}, *trayReloadAction_{}, *trayStartAction_{}, *trayStopAction_{};
    void             updateTraySummary ()
    {
        if ( !tray_ )
            return;
        const QString daemonState = backendRunning_ ? QStringLiteral ( "后台运行中" ) : QStringLiteral ( "后台已停止" );
#ifdef Q_OS_WIN
        const QString text = daemonState;
#else
        const QString text = lastDeviceSummary_ + QStringLiteral ( " · " ) + daemonState;
#endif
        tray_->setToolTip ( QStringLiteral ( "logi-option-open · " ) + text );
        if ( trayStatusAction_ )
            trayStatusAction_->setText ( text );
        if ( trayStartAction_ )
            trayStartAction_->setEnabled ( !backendRunning_ );
        if ( trayStopAction_ )
            trayStopAction_->setEnabled ( backendRunning_ );
    }
#ifdef Q_OS_LINUX
    void importOptionsPlusFile ( const QString& source )
    {
        if ( active_ || !tasks_.empty () || saveTimer_.isActive () )
        {
            message ( QStringLiteral ( "请等待当前设置保存完成。" ), true );
            return;
        }
        auto dir = std::make_shared<QTemporaryDir> ();
        if ( !dir->isValid () )
        {
            message ( QStringLiteral ( "无法创建临时导入目录。" ), true );
            return;
        }
        const auto staged = dir->filePath ( QStringLiteral ( "mappings.ini" ) );
        if ( QFileInfo::exists ( config_ ) )
        {
            const auto existing = readFile ( config_ ).toUtf8 ();
            if ( !writeFile ( staged, existing ) )
            {
                message ( QStringLiteral ( "无法读取当前配置文件。" ), true );
                return;
            }
        }
        const auto previous = readFile ( config_ );
        const auto revision = revision_;
        centralWidget ()->setEnabled ( false );
        submit (
            { QStringLiteral ( "import-options-plus" ),
                { QStringLiteral ( "import-options-plus" ), source, staged },
                [ this, dir, staged, previous, revision ] ( bool ok, const QString& output, const QString& error )
                {
                    centralWidget ()->setEnabled ( true );
                    if ( !ok )
                    {
                        message ( QStringLiteral ( "导入 Options+ 失败：" ) + error, true );
                        return;
                    }
                    if ( revision != revision_ || readFile ( config_ ) != previous )
                    {
                        message ( QStringLiteral ( "配置已更改，导入已取消。" ), true );
                        return;
                    }
                    const auto importedBytes = readFile ( staged ).toUtf8 ();
                    if ( importedBytes.isEmpty () || !writeFile ( config_, importedBytes ) )
                    {
                        message ( QStringLiteral ( "无法保存导入的 Options+ 配置。" ), true );
                        return;
                    }
                    ++revision_;
                    draft_ = QString::fromUtf8 ( importedBytes );
                    {
                        QSignalBlocker block ( profile_ );
                        profile_->clear ();
                        profile_->addItem ( QStringLiteral ( "全局设置" ), QStringLiteral ( "global" ) );
                    }
                    setEditors ( draft_ );
                    rebuildProfiles ();

                    const auto summaryObj = QJsonDocument::fromJson ( output.toUtf8 () ).object ();
                    if ( summaryObj.value ( QStringLiteral ( "battery_notify" ) ).isBool () )
                    {
                        setHudNotificationsEnabled (
                            summaryObj.value ( QStringLiteral ( "battery_notify" ) ).toBool ()
                        );
                    }

                    auto backup = std::make_shared<loo_backup::Configuration> (
                        loo_backup::decode ( std::string_view ( importedBytes.constData (), importedBytes.size () ) )
                    );
                    if ( backup->settings[ 0 ] && !dpiChoices_.isEmpty ()
                         && !dpiChoices_.contains ( *backup->settings[ 0 ] ) )
                    {
                        const int targetDpi = static_cast<int> ( *backup->settings[ 0 ] );
                        int       nearest   = dpiChoices_.front ();
                        for ( int choice : dpiChoices_ )
                        {
                            if ( std::abs ( choice - targetDpi ) < std::abs ( nearest - targetDpi ) )
                                nearest = choice;
                        }
                        backup->settings[ 0 ] = static_cast<unsigned> ( nearest );
                    }
                    const bool canApplyLive =
                        backendRunning_ && confirmedSettings_.value ( QStringLiteral ( "dpi" ) ).isDouble ();
                    if ( !canApplyLive )
                    {
                        message ( QStringLiteral (
                            "已导入 Options+ 参数到 mappings.ini；连接鼠标并启动后台后将应用设备参数。"
                        ) );
                        return;
                    }
                    submit (
                        { QStringLiteral ( "import-op-reload" ),
                            { QStringLiteral ( "reload" ), config_ },
                            [ this, backup ] ( bool okay, const QString& out, const QString& failure )
                            {
                                const auto outcome = loo_ui::platform::reloadResult (
                                    okay,
                                    QJsonDocument::fromJson ( out.toUtf8 () ).object ()
                                );
                                if ( outcome != loo_ui::platform::ReloadResult::Applied )
                                {
                                    message ( QStringLiteral ( "配置已保存，但后台尚未确认应用：" ) + failure, true );
                                    return;
                                }
                                applyImportedSettings ( backup, 0, {} );
                            } }
                    );
                } }
        );
    }

    std::vector<unsigned char> currentCloudSnapshot () const
    {
        const auto bytes = readFile ( config_ ).toUtf8 ();
        auto       backup =
            loo_backup::decode ( std::string_view ( bytes.constData (), static_cast<std::size_t> ( bytes.size () ) ) );
        for ( unsigned i = 0; i < loo_backup::names.size (); ++i )
        {
            const auto key = QString::fromLatin1 (
                loo_backup::names[ i ].data (),
                static_cast<qsizetype> ( loo_backup::names[ i ].size () )
            );
            if ( confirmedSettings_.value ( key ).isDouble () )
            {
                backup.settings[ i ] = static_cast<unsigned> ( confirmedSettings_.value ( key ).toInt () );
            }
        }
        const auto encoded = loo_backup::encode ( backup );
        return { encoded.begin (), encoded.end () };
    }

    void applyCloudDownload (
        const loo_linux::config_sync::Options&       opts,
        const loo_linux::config_sync::SyncResult&    res,
        std::span<const unsigned char>               localBefore,
        std::function<void ( bool, const QString& )> done
    )
    {
        try
        {
            const auto pkgView =
                std::string_view ( reinterpret_cast<const char*> ( res.package.data () ), res.package.size () );
            auto       backup      = std::make_shared<loo_backup::Configuration> ( loo_backup::decode ( pkgView ) );
            const bool hasSettings = std::any_of (
                backup->settings.begin (),
                backup->settings.end (),
                [] ( const auto& v )
                {
                    return v.has_value ();
                }
            );
            if ( hasSettings && backendRunning_ && confirmedSettings_.value ( QStringLiteral ( "dpi" ) ).isDouble ()
                 && backup->settings[ 0 ] && !dpiChoices_.isEmpty ()
                 && !dpiChoices_.contains ( *backup->settings[ 0 ] ) )
            {
                done (
                    false,
                    QStringLiteral ( "云端 DPI (%1) 当前鼠标不支持，未应用。" ).arg ( *backup->settings[ 0 ] )
                );
                return;
            }
            auto candidate = std::make_shared<QTemporaryFile> (
                QFileInfo ( config_ ).absolutePath () + QStringLiteral ( "/.cloud-XXXXXX.ini" )
            );
            if ( !candidate->open ()
                 || candidate->write ( backup->mappings.data (), static_cast<qint64> ( backup->mappings.size () ) )
                        != static_cast<qint64> ( backup->mappings.size () )
                 || !candidate->flush () )
            {
                done ( false, QStringLiteral ( "无法写入临时云端配置文件。" ) );
                return;
            }
            const auto tempPath = candidate->fileName ();
            candidate->close ();
            const auto                       previous = readFile ( config_ );
            const auto                       revision = revision_;
            const std::vector<unsigned char> beforeVec ( localBefore.begin (), localBefore.end () );

            submit (
                { QStringLiteral ( "cloud-validate" ),
                    { QStringLiteral ( "check-config" ), tempPath },
                    [ this,
                        opts,
                        res,
                        backup,
                        candidate,
                        previous,
                        revision,
                        beforeVec,
                        hasSettings,
                        done = std::move ( done ) ] ( bool ok, const QString&, const QString& err ) mutable
                    {
                        if ( !ok )
                        {
                            done ( false, QStringLiteral ( "云端配置校验失败，未修改本地配置：" ) + err );
                            return;
                        }
                        if ( revision != revision_ || readFile ( config_ ) != previous )
                        {
                            done ( false, QStringLiteral ( "同步期间本地配置已变更，已取消应用云端下载。" ) );
                            return;
                        }
                        const bool liveApply = hasSettings && backendRunning_
                                            && confirmedSettings_.value ( QStringLiteral ( "dpi" ) ).isDouble ();
                        try
                        {
                            loo_linux::config_sync::apply_downloaded_mappings (
                                config_.toStdString (),
                                res.package,
                                beforeVec,
                                !liveApply
                            );
                        }
                        catch ( const std::exception& e )
                        {
                            done ( false, QString::fromUtf8 ( e.what () ) );
                            return;
                        }
                        ++revision_;
                        draft_ = readFile ( config_ );
                        {
                            QSignalBlocker block ( profile_ );
                            profile_->clear ();
                            profile_->addItem ( QStringLiteral ( "全局设置" ), QStringLiteral ( "global" ) );
                        }
                        setEditors ( draft_ );
                        rebuildProfiles ();

                        if ( !backendRunning_ )
                        {
                            try
                            {
                                loo_linux::config_sync::acknowledge_download (
                                    config_.toStdString (),
                                    opts,
                                    res,
                                    currentCloudSnapshot ()
                                );
                                done (
                                    true,
                                    hasSettings
                                        ? QStringLiteral ( "云端配置已保存；连接鼠标并启动后台后将应用设备参数。" )
                                        : QStringLiteral ( "远端配置已在本机生效。" )
                                );
                            }
                            catch ( const std::exception& e )
                            {
                                done ( false, QString::fromUtf8 ( e.what () ) );
                            }
                            return;
                        }

                        submit (
                            { QStringLiteral ( "cloud-reload" ),
                                { QStringLiteral ( "reload" ), config_ },
                                [ this, opts, res, backup, liveApply, done = std::move ( done ) ] (
                                    bool           okay,
                                    const QString& out,
                                    const QString& failure
                                ) mutable
                                {
                                    const auto outcome = loo_ui::platform::reloadResult (
                                        okay,
                                        QJsonDocument::fromJson ( out.toUtf8 () ).object ()
                                    );
                                    if ( outcome != loo_ui::platform::ReloadResult::Applied )
                                    {
                                        done (
                                            false,
                                            QStringLiteral ( "配置已保存，但后台未确认应用（已保留 sync-backups）：" )
                                                + failure
                                        );
                                        return;
                                    }
                                    if ( liveApply )
                                    {
                                        applyImportedSettings ( backup, 0, {} );
                                    }
                                    try
                                    {
                                        loo_linux::config_sync::acknowledge_download (
                                            config_.toStdString (),
                                            opts,
                                            res,
                                            currentCloudSnapshot ()
                                        );
                                        done ( true, QStringLiteral ( "远端配置已在本机生效。" ) );
                                    }
                                    catch ( const std::exception& e )
                                    {
                                        done ( false, QString::fromUtf8 ( e.what () ) );
                                    }
                                } }
                        );
                    } }
            );
        }
        catch ( const std::exception& e )
        {
            done ( false, QString::fromUtf8 ( e.what () ) );
        }
    }

    loo_linux::UiPrefs                   prefs_;
    Toggle *                             closeToTrayToggle_{}, *hudNotifyToggle_{};
    loo_ui::linux_panel::CloudSyncGroup* cloudSyncGroup_{};
    loo_ui::linux_panel::PairingPage*    pairingPage_{};
    loo_ui::linux_panel::FlowPage*       flowPage_{};
    QString                              lastDeviceSummary_{ QStringLiteral ( "设备未连接" ) };
    bool                                 lowBatteryNotified_{ false };
#endif
};

int selfTest ()
{
    const auto input    = QStringLiteral ( "# preserved\n[global]\n0052 = MouseMiddle\n[other]\nx = y\n" );
    const auto replaced = replaceGlobalBinding ( input, QStringLiteral ( "0052" ), QStringLiteral ( "MouseBack" ) );
    if ( globalBindings ( replaced ).value ( QStringLiteral ( "0052" ) ) != QStringLiteral ( "MouseBack" ) )
        return 1;
    const auto inserted =
        replaceGlobalBinding ( replaced, QStringLiteral ( "thumb.left" ), QStringLiteral ( "VolumeDown" ) );
    if ( !inserted.contains ( QStringLiteral ( "[other]\nx = y" ) )
         || globalBindings ( inserted ).value ( QStringLiteral ( "thumb.left" ) ) != QStringLiteral ( "VolumeDown" ) )
        return 2;
    QTemporaryDir directory;
    if ( !directory.isValid () )
        return 3;
    const auto path = directory.filePath ( QStringLiteral ( "mappings.ini" ) );
    Window     window ( path, false );
    window.applyStatus (
        QJsonObject{
            { QStringLiteral ( "device" ), QStringLiteral ( "Fixture mouse" ) },
            { QStringLiteral ( "battery" ), 95 },
            { QStringLiteral ( "dpi_choices" ), QJsonArray{ 800, 1600, 3200, 4000, 5000, 8000 } },
            { QStringLiteral ( "settings" ),
                QJsonObject{
                    { QStringLiteral ( "dpi" ), 1600 },
                    { QStringLiteral ( "smartshift" ), 25 },
                    { QStringLiteral ( "hires" ), 1 },
                    { QStringLiteral ( "invert" ), 0 }
                } }
        }
    );
    if ( !window.fixtureStateCorrect () )
        return 4;
    const auto capture = qEnvironmentVariable ( "LOGI_TEST_EVIDENCE" );
    if ( !capture.isEmpty () )
    {
        if ( !QDir ().mkpath ( capture ) )
            return 7;
        window.applyStatus (
            QJsonObject{
                { QStringLiteral ( "device" ), QStringLiteral ( "MX Master 3S" ) },
                { QStringLiteral ( "battery" ), 90 },
                { QStringLiteral ( "firmware" ), QStringLiteral ( "RBM 22.02.B0009" ) },
                { QStringLiteral ( "serial" ), QStringLiteral ( "EFF039C0" ) },
                { QStringLiteral ( "dpi_choices" ), QJsonArray{ 800, 1600, 3200, 4000, 5000, 8000 } },
                { QStringLiteral ( "settings" ),
                    QJsonObject{
                        { QStringLiteral ( "dpi" ), 1600 },
                        { QStringLiteral ( "smartshift" ), 25 },
                        { QStringLiteral ( "hires" ), 1 },
                        { QStringLiteral ( "invert" ), 0 },
                        { QStringLiteral ( "thumb-invert" ), 0 }
                    } }
            }
        );
        window.resize ( 1492, 848 );
        window.show ();
        auto save = [ & ] ( const QString& file )
        {
            QApplication::processEvents ();
            return window.grab ().save ( QDir ( capture ).filePath ( file ) );
        };
        auto settle = [] ( int ms = 240 )
        {
            QEventLoop loop;
            QTimer::singleShot ( ms, &loop, &QEventLoop::quit );
            loop.exec ();
        };
        if ( !save ( "preview-home.png" ) )
            return 8;
        window.findChild<QToolButton*> ( "openDevice" )->click ();
        window.findChild<QPushButton*> ( "nav1" )->click ();
        if ( !save ( "preview-buttons.png" ) )
            return 9;
        auto* tabs = window.findChild<QTabWidget*> ( "pages" );
        for ( auto name : { "nav0", "nav1", "nav5", "nav6", "nav7" } )
        {
            auto* nav = window.findChild<QPushButton*> ( name );
            if ( !nav
                 || nav->width ()
                        < nav->fontMetrics ().horizontalAdvance ( nav->text () ) + nav->iconSize ().width () + 24 )
                return 11;
        }
        window.findChild<QPushButton*> ( "nav5" )->click ();
        if ( !save ( "preview-easy.png" ) )
            return 15;
        window.findChild<QPushButton*> ( "nav6" )->click ();
        if ( !save ( "preview-flow.png" ) )
            return 19;
        window.findChild<QPushButton*> ( "homeNavigation" )->click ();
        window.findChild<QPushButton*> ( "navSmart" )->click ();
        if ( !save ( "preview-smart.png" ) )
            return 20;
        window.findChild<QPushButton*> ( "createSmart" )->click ();
        settle ( 160 );
        if ( !save ( "preview-smart-editor.png" ) )
            return 22;
        window.findChild<QPushButton*> ( "homeNavigation" )->click ();
        window.findChild<QPushButton*> ( "homeNavigation" )->click ();
        window.findChild<QPushButton*> ( "navRing" )->click ();
        if ( !save ( "preview-ring.png" ) )
            return 23;
        window.findChild<QPushButton*> ( "homeNavigation" )->click ();
        window.findChild<QToolButton*> ( "openDevice" )->click ();
        window.findChild<QPushButton*> ( "nav7" )->click ();
        if ( !save ( "preview-settings.png" ) )
            return 21;
        window.findChild<QPushButton*> ( "openAdvanced" )->click ();
        if ( !save ( "preview-advanced.png" ) )
            return 24;
        window.findChild<QPushButton*> ( "nav0" )->click ();
        if ( !save ( "preview-pointer.png" ) )
            return 25;
        tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_1" )->click ();
        settle ( 240 );
        auto* input = window.findChild<QSpinBox*> ( "pointerDpi" );
        auto* mode  = window.findChild<QCheckBox*> ( "extendedDpi" );
        if ( !mode || !mode->isEnabled () || !input || input->isVisible () || !save ( "preview-percent.png" ) )
            return 16;
        mode->click ();
        if ( !input || !input->isVisible () || input->buttonSymbols () != QAbstractSpinBox::NoButtons )
            return 12;
        input->stepUp ();
        if ( input->value () != 3200 )
            return 13;
        input->stepDown ();
        if ( input->value () != 1600 )
            return 14;
        input->setValue ( 5000 );
        // Simulate hardware confirmation so the preview reflects synchronized input + callout.
        window.applyStatus (
            QJsonObject{
                { QStringLiteral ( "device" ), QStringLiteral ( "MX Master 3S" ) },
                { QStringLiteral ( "battery" ), 90 },
                { QStringLiteral ( "firmware" ), QStringLiteral ( "RBM 22.02.B0009" ) },
                { QStringLiteral ( "serial" ), QStringLiteral ( "EFF039C0" ) },
                { QStringLiteral ( "dpi_choices" ), QJsonArray{ 800, 1600, 3200, 4000, 5000, 8000 } },
                { QStringLiteral ( "settings" ),
                    QJsonObject{
                        { QStringLiteral ( "dpi" ), 5000 },
                        { QStringLiteral ( "smartshift" ), 25 },
                        { QStringLiteral ( "hires" ), 1 },
                        { QStringLiteral ( "invert" ), 0 },
                        { QStringLiteral ( "thumb-invert" ), 0 }
                    } }
            }
        );
        if ( input->value () != 5000 || !save ( "preview-dpi.png" ) )
            return 17;
        tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_0" )->click ();
        settle ( 240 );
        if ( !save ( "preview-main-wheel.png" ) )
            return 26;
        tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_1" )->click ();
        mode->click ();
        if ( input->value () != 4000 || input->isVisible () )
            return 18;
        window.findChild<QPushButton*> ( "closePointerDrawer" )->click ();
        window.findChild<QPushButton*> ( "nav1" )->click ();
        tabs->widget ( 1 )->findChild<QPushButton*> ( "hotspot_2" )->click ();
        settle ( 250 );
        if ( !save ( "preview-wheel.png" ) )
            return 10;
    }
#ifdef Q_OS_LINUX
    window.enableTray ( false ); // Must degrade gracefully under offscreen/headless mode.
    window.setCloseToTrayEnabled ( true );
    window.setHudNotificationsEnabled ( false );
    window.setLogLevelPreference ( QStringLiteral ( "debug" ) );
    if ( !window.closeToTrayEnabled () || window.hudNotificationsEnabled ()
         || window.logLevel () != QStringLiteral ( "debug" ) )
        return 6;
#endif
    if ( QFileInfo::exists ( path ) )
        return 5; // No config, acceptance marker, CLI, or HID access in this test.
    return 0;
}

#ifdef LOGI_GUI_TEST
int interactionTests ()
{
    if ( qEnvironmentVariableIsSet ( "LOGI_TEST_REQUIRE_NATIVE_WAYLAND" )
         && !QGuiApplication::platformName ().startsWith ( QStringLiteral ( "wayland" ) ) )
    {
        qCritical ( "GUI interaction test requires the actual native Wayland platform" );
        return 29;
    }
    QTemporaryDir directory;
    if ( !directory.isValid () )
        return 10;
    const auto path = directory.filePath ( QStringLiteral ( "mappings.ini" ) );
    const auto initial =
        loo_ui::platform::fallbackConfig ()
        + QStringLiteral (
            "\n[ring]\nMedia = Folder(Media)\nMute = Mute\n[ring/Media]\nNext = NextTrack\nPrevious = PreviousTrack\n"
        );
    if ( !writeFile ( path, initial.toUtf8 () ) )
        return 11;
    Window window ( path, true, false ); // Real asynchronous validator, no HID queries or backend start.
    window.show ();
    if ( !QTest::qWaitForWindowExposed ( &window ) )
    {
        const auto* handle = window.windowHandle ();
        auto*       screen = handle ? handle->screen () : QGuiApplication::primaryScreen ();
        qCritical () << "GUI exposure failure: platform=" << QGuiApplication::platformName ()
                     << "visible=" << window.isVisible () << "exposed=" << ( handle && handle->isExposed () )
                     << "visibility=" << ( handle ? int ( handle->visibility () ) : -1 )
                     << "geometry=" << window.geometry () << "screen=" << ( screen ? screen->geometry () : QRect{} )
                     << "active=" << QApplication::activeWindow () << "modal=" << QApplication::activeModalWidget ()
                     << "popup=" << QApplication::activePopupWidget ();
        if ( QGuiApplication::platformName () == QStringLiteral ( "xcb" ) )
        {
            const auto xid     = QStringLiteral ( "0x" ) + QString::number ( window.winId (), 16 );
            auto       inspect = [] ( const QString& tool, const QStringList& args )
            {
                QProcess query;
                query.setProcessChannelMode ( QProcess::MergedChannels );
                query.start ( tool, args );
                if ( query.waitForFinished ( 2000 ) )
                    qCritical ().noquote () << tool << args << query.readAll ();
            };
            inspect ( QStringLiteral ( "xwininfo" ), { "-id", xid, "-stats", "-tree" } );
            inspect ( QStringLiteral ( "xprop" ), { "-id", xid, "WM_STATE", "_NET_WM_STATE", "_NET_WM_DESKTOP" } );
            inspect (
                QStringLiteral ( "xprop" ),
                { "-root",
                    "_NET_ACTIVE_WINDOW",
                    "_NET_CLIENT_LIST",
                    "_NET_SUPPORTING_WM_CHECK",
                    "_NET_CURRENT_DESKTOP" }
            );
        }
        const auto evidence = qEnvironmentVariable ( "LOGI_TEST_EVIDENCE" );
        if ( !evidence.isEmpty () && screen && QDir ().mkpath ( evidence ) )
        {
            const auto root = screen->grabWindow ( 0 );
            if ( root.isNull ()
                 || !root.save ( QDir ( evidence ).filePath ( QStringLiteral ( "gui-exposure-failure-root.png" ) ) ) )
                qWarning ( "The platform could not capture the root window after exposure failure." );
        }
        return 12;
    }
    const auto evidence   = qEnvironmentVariable ( "LOGI_TEST_EVIDENCE" );
    auto       screenshot = [ & ] ( QWidget& widget, const QString& name )
    {
        if ( evidence.isEmpty () )
            return true;
        QTest::qWait ( 210 ); // capture the settled page after the 180 ms reveal
        QApplication::processEvents ();
        if ( widget.layout () )
            widget.layout ()->activate ();
        QApplication::processEvents ();
        return QDir ().mkpath ( evidence ) && widget.grab ().save ( QDir ( evidence ).filePath ( name ) );
    };
    if ( !screenshot ( window, QStringLiteral ( "linux-home.png" ) ) )
        return 26;
    auto* homeTabs = window.findChild<QTabWidget*> ( "pages" );
    for ( const auto& entry : QList<QPair<QString, int>>{ { "homeSettings", 7 }, { "homeAddDevice", 5 } } )
    {
        auto* button = window.findChild<QPushButton*> ( entry.first );
        if ( !button || !button->isVisible () )
            return 64;
        QTest::mouseClick ( button, Qt::LeftButton );
        if ( homeTabs->currentIndex () != entry.second )
            return 65;
        QTest::mouseClick ( window.findChild<QPushButton*> ( "homeNavigation" ), Qt::LeftButton );
        if ( homeTabs->currentIndex () != 8 )
            return 66;
    }
    QTest::mouseClick ( window.findChild<QToolButton*> ( QStringLiteral ( "openDevice" ) ), Qt::LeftButton );
    if ( !screenshot ( window, QStringLiteral ( "linux-main-settings.png" ) ) )
        return 26;
    auto await = [] ( const std::function<bool ()>& condition )
    {
        QElapsedTimer elapsed;
        elapsed.start ();
        while ( !condition () && elapsed.elapsed () < 10000 )
            QTest::qWait ( 20 );
        return condition ();
    };
    auto* tabs = window.findChild<QTabWidget*> ( QStringLiteral ( "pages" ) );
#ifdef Q_OS_LINUX
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav5" ) ), Qt::LeftButton );
    if ( !window.findChild<QPushButton*> ( QStringLiteral ( "openBluetoothPair" ) )->isVisible () )
        return 60;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav6" ) ), Qt::LeftButton );
    auto* flowPin = window.findChild<QLineEdit*> ( QStringLiteral ( "flowPin" ) );
    if ( !flowPin || flowPin->echoMode () != QLineEdit::Password )
        return 61;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "generateFlowPin" ) ), Qt::LeftButton );
    if ( flowPin->text ().isEmpty () )
        return 62;
    flowPin->clear ();
#endif
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav7" ) ), Qt::LeftButton );
    if ( !window.findChild<QPushButton*> ( QStringLiteral ( "exportConfiguration" ) )->isVisible ()
         || !window.findChild<QPushButton*> ( QStringLiteral ( "importConfiguration" ) )->isVisible () )
        return 50;
#ifdef Q_OS_LINUX
    if ( !window.findChild<QPushButton*> ( QStringLiteral ( "importOptionsPlus" ) )->isVisible ()
         || !window.findChild<QCheckBox*> ( QStringLiteral ( "closeToTrayToggle" ) )->isVisible ()
         || !window.findChild<QCheckBox*> ( QStringLiteral ( "hudNotifyToggle" ) )->isVisible ()
         || !window.findChild<QCheckBox*> ( QStringLiteral ( "autostartToggle" ) )
         || !window.findChild<QComboBox*> ( QStringLiteral ( "logLevelCombo" ) )
         || !window.findChild<QGroupBox*> ( QStringLiteral ( "cloudSyncGroup" ) )
         || !window.findChild<QComboBox*> ( QStringLiteral ( "cloudProvider" ) )
         || !window.findChild<QPushButton*> ( QStringLiteral ( "cloudSyncNow" ) )
         || !window.findChild<QPushButton*> ( QStringLiteral ( "cloudSaveOptions" ) ) )
        return 63;
    if ( !loo_ui::linux_panel::exerciseFolderSync () )
        return 149;
#endif
    const auto backupPath = directory.filePath ( QStringLiteral ( "backup.ini" ) );
    // The real CLI validator may still be running on fast test desktops.
    if ( !await (
             [ & ]
             {
                 return !window.configurationBusy ();
             }
         ) )
    {
        qCritical ( "Configuration queue still busy before export" );
        return 51;
    }
    if ( !window.exportConfiguration ( backupPath ) )
        return 51;
    const auto backup = loo_backup::decode ( readFile ( backupPath ).toUtf8 ().toStdString () );
    if ( backup.mappings != initial.toUtf8 ().toStdString () )
        return 52;
    const auto imported = initial + QStringLiteral ( "\n[import-test]\n0053=Ctrl+C\n" );
    if ( !writeFile (
             backupPath,
             QByteArray::fromStdString ( loo_backup::encode ( { imported.toUtf8 ().toStdString () } ) )
         ) )
        return 53;
    window.importConfiguration ( backupPath );
    if ( !await (
             [ & ]
             {
                 return readFile ( path ) == imported;
             }
         ) )
        return 54;
    if ( !writeFile ( backupPath, "# Logi Options Open backup v2\n[global]\n0053=None\n" ) )
        return 55;
    window.importConfiguration ( backupPath );
    if ( readFile ( path ) != imported )
        return 56;
    if ( !writeFile ( backupPath, "[global]\n0053=UnsupportedAction\n" ) )
        return 57;
    window.importConfiguration ( backupPath );
    if ( !await (
             [ & ]
             {
                 return window.centralWidget ()->isEnabled ();
             }
         )
         || readFile ( path ) != imported )
        return 58;
    if ( !screenshot ( window, QStringLiteral ( "linux-config-transfer.png" ) ) )
        return 59;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav1" ) ), Qt::LeftButton );
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "openAddProfile" ) ), Qt::LeftButton );
    auto* appPicker = window.findChild<QListWidget*> ( QStringLiteral ( "appPickerList" ) );
    if ( !appPicker || appPicker->count () < 3 )
        return 67;
    auto* drawerHost = window.findChild<QWidget*> ( QStringLiteral ( "rightDrawerHost" ) );
    if ( !drawerHost
         || !await (
             [ & ]
             {
                 return !drawerHost->graphicsEffect ();
             }
         ) )
        return 69;
    if ( !screenshot ( window, QStringLiteral ( "preview-add-app-drawer.png" ) ) )
        return 26;
    auto* profileName = window.findChild<QLineEdit*> ( QStringLiteral ( "profileName" ) );
    QTest::mouseClick ( profileName, Qt::LeftButton );
    QTest::keyClicks ( profileName, "firefox" );
    auto* profileNote = window.findChild<QLineEdit*> ( QStringLiteral ( "profileNote" ) );
    if ( !profileNote || !profileNote->isVisible () )
        return 68;
    profileNote->setText ( QStringLiteral ( "Browser = test" ) );
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "addProfile" ) ), Qt::LeftButton );
    const auto testProfile = loo_ui::platform::profileName ( QStringLiteral ( "firefox" ) );
    if ( !await (
             [ & ]
             {
                 const auto meta = readSectionMeta ( readFile ( path ) ).value ( testProfile );
                 return !meta.title.isEmpty () && meta.note == QStringLiteral ( "Browser = test" );
             }
         ) )
    {
        const auto* status = window.findChild<QLabel*> ( QStringLiteral ( "statusMessage" ) );
        std::fprintf (
            stderr,
            "Expected %s; validation: %s; fixture: %s\n",
            qPrintable ( testProfile ),
            status ? qPrintable ( status->text () ) : "(none)",
            qPrintable ( readFile ( path ) )
        );
        return 13;
    }
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav1" ) ), Qt::LeftButton );
    auto* actions = window.findChild<QListWidget*> ( "actionChoices" );
    auto  pick    = [ & ] ( QString label )
    {
        const auto rows = actions->findItems ( label, Qt::MatchExactly );
        if ( rows.size () != 1 || !actions->isVisible () )
            return false;
        actions->scrollToItem ( rows.first () );
        QTest::mouseClick (
            actions->viewport (),
            Qt::LeftButton,
            Qt::NoModifier,
            actions->visualItemRect ( rows.first () ).center ()
        );
        return true;
    };
    struct PaintProbe final : QObject
    {
        QElapsedTimer timer;
        QList<qint64> paints;
        bool          eventFilter ( QObject*, QEvent* event ) override
        {
            if ( event->type () == QEvent::UpdateRequest )
                paints.append ( timer.nsecsElapsed () / 1000 );
            return false;
        }
    } probe;
    probe.timer.start ();
    window.installEventFilter ( &probe );
    QTest::mouseClick ( tabs->widget ( 1 )->findChild<QPushButton*> ( "hotspot_2" ), Qt::LeftButton );
    const auto clickUs = probe.timer.nsecsElapsed () / 1000;
    QTest::qWait ( 280 );
    const auto frames = probe.paints.size ();
    QTest::qWait ( 250 );
    window.removeEventFilter ( &probe );
    qInfo () << "drawer click_us" << clickUs << "window update requests_us" << probe.paints.mid ( 0, frames )
             << "idle updates in 250ms" << probe.paints.size () - frames;
    if ( !actions || actions->count () != 9 || !pick ( "水平滚动" ) )
        return 81;
    if ( !await (
             [ & ]
             {
                 const auto profile = globalBindings ( readFile ( path ), testProfile );
                 return profile.value ( "thumb.left" ) == "ScrollLeft"
                     && profile.value ( "thumb.right" ) == "ScrollRight";
             }
         ) )
        return 82;
    if ( !screenshot ( window, "linux-wheel-presets.png" ) )
        return 83;
    QTest::mouseClick ( tabs->widget ( 1 )->findChild<QPushButton*> ( "hotspot_5" ), Qt::LeftButton );
    if ( !pick ( "媒体控制" )
         || !await (
             [ & ]
             {
                 const auto profile = globalBindings ( readFile ( path ), testProfile );
                 return profile.value ( "00c3" ) == "PlayPause" && profile.value ( "00c3.left" ) == "PreviousTrack"
                     && profile.value ( "00c3.right" ) == "NextTrack" && profile.value ( "00c3.up" ) == "VolumeUp"
                     && profile.value ( "00c3.down" ) == "VolumeDown";
             }
         ) )
        return 84;
    if ( !screenshot ( window, "linux-gesture-presets.png" ) )
        return 85;
    QTest::mouseClick (
        tabs->widget ( 1 )->findChild<QPushButton*> ( QStringLiteral ( "hotspot_4" ) ),
        Qt::LeftButton
    );
    if ( !pick ( "复制" )
         || !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( "0053" ) == "Ctrl+C";
             }
         ) )
        return 86;
    QTest::mouseClick ( window.findChild<QPushButton*> ( "bindingMore" ), Qt::LeftButton );
    if ( actions->count () < 15 )
        return 87;
    auto* filter = window.findChild<QLineEdit*> ( "filterActions" );
    QTest::keyClicks ( filter, "Ctrl+Tab" );
    int visibleRows = 0;
    for ( int i = 0; i < actions->count (); ++i )
        if ( !actions->item ( i )->isHidden () )
            ++visibleRows;
    if ( visibleRows != 1 )
        return 88;
    filter->clear ();
    if ( !pick ( "计算机功能" ) || !actions->findItems ( "复制", Qt::MatchExactly ).first ()->isHidden () )
        return 108;
    if ( !pick ( "计算机功能" ) || actions->findItems ( "复制", Qt::MatchExactly ).first ()->isHidden () )
        return 109;
    if ( !screenshot ( window, "linux-computer-actions.png" ) )
        return 110;
    auto bindingIs = [ & ] ( const QString& expected, const QString& key = "0053" )
    {
        return await (
            [ & ]
            {
                return globalBindings ( readFile ( path ), testProfile ).value ( key ) == expected;
            }
        );
    };
    for (
        const auto& [ caption, code ] : QList<QPair<QString, QString>>{
            { "撤销", "Ctrl+Z" },
            { "重做", "Ctrl+Y" },
            { "复制", "Ctrl+C" },
            { "剪切", "Ctrl+X" },
            { "粘贴", "Ctrl+V" }
        }
    )
    {
        filter->setText ( caption );
        if ( !pick ( caption ) || !bindingIs ( code ) )
            return 111;
    }
    filter->setText ( "剪切" );
    const auto handleRect = actions->visualItemRect ( actions->findItems ( "剪切", Qt::MatchExactly ).first () );
    auto*      dropTarget = tabs->widget ( 1 )->findChild<QPushButton*> ( "hotspot_3" );
    const auto dest = actions->viewport ()->mapFromGlobal ( dropTarget->mapToGlobal ( dropTarget->rect ().center () ) );
    QTest::mousePress (
        actions->viewport (),
        Qt::LeftButton,
        Qt::NoModifier,
        QPoint ( 16, handleRect.center ().y () )
    );
    QTest::mouseMove ( actions->viewport (), dest, 60 );
    QTest::mouseRelease ( actions->viewport (), Qt::LeftButton, Qt::NoModifier, dest );
    if ( !bindingIs ( "Ctrl+X", "0056" ) || !bindingIs ( "Ctrl+V" ) )
        return 112;
    for (
        const auto& [ caption, target ] : QList<QPair<QString, QString>>{
            { "打开文件", path },
            { "打开文件夹", directory.path () },
            { "打开应用程序", QCoreApplication::applicationFilePath () }
        }
    )
    {
        filter->setText ( caption );
        QTimer::singleShot (
            0,
            &window,
            [ target ]
            {
                auto* chooser = qobject_cast<QFileDialog*> ( QApplication::activeModalWidget () );
                if ( !chooser )
                    return;
                QTimer::singleShot ( 3000, chooser, &QDialog::reject );
                if ( QFileInfo ( target ).isDir () )
                    chooser->setDirectory ( target );
                else
                    chooser->selectFile ( target );
                QTimer::singleShot (
                    80,
                    chooser,
                    [ chooser ]
                    {
                        static_cast<QDialog*> ( chooser )->accept ();
                    }
                );
            }
        );
        QString command = "Open";
#ifdef Q_OS_LINUX
        if ( caption == "打开应用程序" )
            command = "Launch";
#endif
        if ( !pick ( caption ) || !bindingIs ( command + "(" + target + ")" ) )
            return 113;
    }
    qInfo () << "Computer actions: Chinese filter, collapse, five edits, drag to Forward, file, folder and application "
                "persisted";
    QTest::mouseClick ( window.findChild<QPushButton*> ( "bindingCustom" ), Qt::LeftButton );
    auto* mapping = window.findChild<QComboBox*> ( QStringLiteral ( "binding_0053" ) );
    QTest::mouseClick ( mapping->lineEdit (), Qt::LeftButton );
    QTest::keyClick ( mapping->lineEdit (), Qt::Key_A, Qt::ControlModifier );
    QTest::keyClicks ( mapping->lineEdit (), "Ctrl+Tab" );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( QStringLiteral ( "0053" ) )
                     == QStringLiteral ( "Ctrl+Tab" );
             }
         ) )
        return 14;
    if ( globalBindings ( readFile ( path ) ).value ( QStringLiteral ( "0053" ) ) != QStringLiteral ( "MouseBack" ) )
        return 15;
    QTest::mouseClick ( window.findChild<QPushButton*> ( "bindingCustom" ), Qt::LeftButton );
    QTest::mouseClick ( window.findChild<QPushButton*> ( "bindingMore" ), Qt::LeftButton );
    if ( !screenshot ( window, QStringLiteral ( "linux-button-sidebar.png" ) ) )
        return 30;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "closeButtonDrawer" ) ), Qt::LeftButton );
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "nav0" ) ), Qt::LeftButton );
    QTest::mouseClick (
        tabs->widget ( 0 )->findChild<QPushButton*> ( QStringLiteral ( "hotspot_1" ) ),
        Qt::LeftButton
    );
    if ( !screenshot ( window, QStringLiteral ( "linux-pointer-sidebar.png" ) ) )
        return 31;
    QTest::mouseClick ( tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_2" ), Qt::LeftButton );
    auto* speed = window.findChild<QSlider*> ( "thumbSpeed" );
    if ( !speed->isVisible () )
        return 89;
    QTest::keyClick ( speed, Qt::Key_End );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ) ).value ( "thumb.speed" ) == "200";
             }
         ) )
        return 90;
    if ( tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_1" )->accessibleDescription ().contains ( "100 DPI" ) )
        return 95;
    if ( !screenshot ( window, "linux-thumb-speed.png" ) )
        return 91;
    window.applyStatus (
        QJsonObject{
            { "device", "MX Master 3S · 测试设备" },
            { "battery", 80 },
            { "dpi_choices", QJsonArray{ 800, 1600, 5000 } },
            { "settings",
                QJsonObject{
                    { "dpi", 5000 },
                    { "smartshift", 12 },
                    { "ratchet", 1 },
                    { "hires", 0 },
                    { "invert", 0 },
                    { "thumb-invert", 0 }
                } }
        }
    );
    QTest::mouseClick ( tabs->widget ( 0 )->findChild<QPushButton*> ( "hotspot_0" ), Qt::LeftButton );
    auto* sensitivity = window.findChild<QSlider*> ( "shiftSensitivity" );
    if ( !sensitivity->isVisible () || sensitivity->value () != 82
         || !screenshot ( window, "linux-wheel-settings.png" ) )
        return 101;
    auto* home = window.findChild<QPushButton*> ( QStringLiteral ( "homeNavigation" ) );
    if ( !home || !home->isVisible () )
        return 32;
    QTest::mouseClick ( home, Qt::LeftButton );
    auto* smartNavigation = window.findChild<QPushButton*> ( QStringLiteral ( "navSmart" ) );
    if ( !await (
             [ & ]
             {
                 return tabs->currentIndex () == 8 && smartNavigation->isVisible ();
             }
         ) )
        return 33;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "navSmart" ) ), Qt::LeftButton );
    if ( !screenshot ( window, "linux-smart-library.png" ) )
        return 98;
    QTest::mouseClick ( window.findChild<QPushButton*> ( "manageActions" ), Qt::LeftButton );
    if ( !screenshot ( window, "linux-smart-manage.png" ) )
        return 99;
    QTest::mouseClick ( window.findChild<QPushButton*> ( "createSmart" ), Qt::LeftButton );
    if ( !await (
             [ & ]
             {
                 return tabs->currentIndex () == 2
                     && window.findChild<QPushButton*> ( QStringLiteral ( "addStep" ) )->isVisible ();
             }
         ) )
        return 34;
    auto* nameField = window.findChild<QLineEdit*> ( "smartName" );
    auto* tagField  = window.findChild<QLineEdit*> ( "smartTag" );
    QTest::keyClicks ( nameField, "Focus" );
    QTest::keyClicks ( tagField, "Work" );
    if ( !await (
             [ & ]
             {
                 const auto data = readFile ( path );
                 return data.contains ( "Focus" ) && data.contains ( "Work" );
             }
         ) )
        return 102;
    auto* trigger = window.findChild<QComboBox*> ( "smartTrigger" );
    trigger->showPopup ();
    if ( !await (
             [ & ]
             {
                 return trigger->view ()->isVisible ();
             }
         ) )
        return 105;
    if ( !screenshot ( *trigger->view (), "linux-trigger-menu.png" ) )
        return 106;
    QTest::keyClick ( trigger->view (), Qt::Key_Escape );
    if ( !await (
             [ & ]
             {
                 return !trigger->view ()->isVisible ();
             }
         ) )
        return 107;
    trigger->setCurrentIndex ( 1 );
    if ( !nameField->text ().isEmpty () || !tagField->text ().isEmpty () )
        return 103;
    trigger->setCurrentIndex ( 0 );
    if ( nameField->text () != "Focus" || tagField->text () != "Work" )
        return 104;
    QTest::mouseClick ( window.findChild<QPushButton*> ( QStringLiteral ( "addStep" ) ), Qt::LeftButton );
    auto* steps = window.findChild<QTableWidget*> ( QStringLiteral ( "smartSteps" ) );
    auto* value = static_cast<QLineEdit*> ( steps->cellWidget ( steps->rowCount () - 1, 1 ) );
    QTest::mouseClick ( value, Qt::LeftButton );
    QTest::keyClick ( value, Qt::Key_A, Qt::ControlModifier );
    QTest::keyClicks ( value, "240" );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile )
                     .value ( QStringLiteral ( "0052" ) )
                     .endsWith ( QStringLiteral ( "Wait(240)" ) );
             }
         ) )
        return 16;
    if ( !screenshot ( window, QStringLiteral ( "linux-smart-actions.png" ) ) )
        return 27;
    auto* handle   = steps->verticalHeader ()->viewport ();
    auto  dragStep = [ & ] ( int from, int to )
    {
        qInfo () << "Smart Actions drag" << from << to;
        const QPoint start ( 28, steps->rowViewportPosition ( from ) + 24 ),
            end ( 28, steps->rowViewportPosition ( to ) + 24 );
        QTest::mousePress ( handle, Qt::LeftButton, Qt::NoModifier, start );
        QTest::qWait ( 75 );
        QMouseEvent move (
            QEvent::MouseMove,
            QPointF ( end ),
            QPointF ( handle->mapToGlobal ( end ) ),
            Qt::NoButton,
            Qt::LeftButton,
            Qt::NoModifier
        );
        QApplication::sendEvent ( handle, &move );
        QTest::mouseRelease ( handle, Qt::LeftButton, Qt::NoModifier, end );
    };
    const auto beforeDrag = globalBindings ( readFile ( path ), testProfile ).value ( "0052" );
    if ( steps->rowCount () < 2 )
        return 92;
    dragStep ( steps->rowCount () - 1, 0 );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( "0052" ).startsWith ( "Wait(240);" );
             }
         ) )
        return 93;
    dragStep ( 0, steps->rowCount () - 1 );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( "0052" ) == beforeDrag;
             }
         ) )
        return 94;
    QTest::mouseClick ( window.findChild<QPushButton*> ( "addStep" ), Qt::LeftButton );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( "0052" ) == beforeDrag + ";Wait(100)";
             }
         ) )
        return 96;
    QTest::mouseClick ( steps->cellWidget ( steps->rowCount () - 1, 2 ), Qt::LeftButton );
    if ( !await (
             [ & ]
             {
                 return globalBindings ( readFile ( path ), testProfile ).value ( "0052" ) == beforeDrag;
             }
         ) )
        return 97;
    qInfo () << "Smart Actions deletion persisted";
    value = static_cast<QLineEdit*> ( steps->cellWidget ( steps->rowCount () - 1, 1 ) );
    if ( !value || value->text () != "240" )
        return 100;
    value->setFocus ();
    const auto valid = readFile ( path );
    QTest::keyClick ( value, Qt::Key_A, Qt::ControlModifier );
    QTest::keyClicks ( value, "not-a-number" );
    auto* status = window.findChild<QLabel*> ( QStringLiteral ( "statusMessage" ) );
    if ( !await (
             [ & ]
             {
                 return status->text ().contains ( QStringLiteral ( "Invalid" ), Qt::CaseInsensitive );
             }
         ) )
        return 17;
    if ( readFile ( path ) != valid )
        return 18;
    QTest::keyClick ( value, Qt::Key_A, Qt::ControlModifier );
    QTest::keyClicks ( value, "300" );
    if ( !await (
             [ & ]
             {
                 return readFile ( path ).contains ( QStringLiteral ( "Wait(300)" ) );
             }
         ) )
        return 19;
    QString selected;
    auto    ownsFocus = [] ( QWidget& widget )
    {
        auto* focus = QApplication::focusWidget ();
        return widget.isActiveWindow () && focus && ( focus == &widget || widget.isAncestorOf ( focus ) );
    };
    loo_ui::RingDialog ring ( loo_ui::readRing ( initial ), &window );
    ring.selected = [ & ] ( const QString& action )
    {
        selected = action;
    };
    ring.show ();
    if ( !QTest::qWaitForWindowExposed ( &ring )
         || !await (
             [ & ]
             {
                 return ownsFocus ( ring );
             }
         ) )
    {
        qCritical () << "Ring failed to acquire real focus" << QApplication::activeWindow ()
                     << QApplication::focusWidget ();
        return 20;
    }
    QTest::mouseClick ( ring.findChild<QPushButton*> ( QStringLiteral ( "ringItem0" ) ), Qt::LeftButton );
    QTest::qWait ( 10 );
    if ( ring.findChild<QPushButton*> ( QStringLiteral ( "ringBack" ) )->text () != QStringLiteral ( "Back" ) )
        return 21;
    if ( !screenshot ( ring, QStringLiteral ( "linux-ring-submenu.png" ) ) )
        return 28;
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_Escape );
    QTest::qWait ( 10 );
    if ( ring.findChild<QPushButton*> ( QStringLiteral ( "ringBack" ) )->text () != QStringLiteral ( "Close" ) )
        return 22;
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_1 );
    QTest::qWait ( 10 );
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_Right );
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_Return );
    if ( selected != QStringLiteral ( "PreviousTrack" ) || ring.isVisible () )
        return 23;
    loo_ui::RingDialog cancel ( loo_ui::readRing ( initial ), &window );
    cancel.show ();
    if ( !QTest::qWaitForWindowExposed ( &cancel )
         || !await (
             [ & ]
             {
                 return ownsFocus ( cancel );
             }
         ) )
        return 24;
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_Escape );
    if ( cancel.isVisible () )
        return 25;
    window.close ();
    qInfo (
        "Qt interaction tests passed: profile isolation, edits, durable save, rejected invalid config, ring "
        "mouse/keyboard/navigation/cancel."
    );
    return 0;
}
int standaloneRingTest ()
{
    if ( qEnvironmentVariableIsSet ( "LOGI_TEST_REQUIRE_NATIVE_WAYLAND" )
         && !QGuiApplication::platformName ().startsWith ( "wayland" ) )
        return 43;
    QString            selected;
    loo_ui::RingDialog ring ( loo_ui::readRing ( QStringLiteral ( "[ring]\nMute = Mute\n" ) ) );
    ring.selected = [ & ] ( const QString& action )
    {
        selected = action;
    };
    ring.show ();
    if ( !QTest::qWaitForWindowExposed ( &ring ) )
        return 40;
    QElapsedTimer wait;
    wait.start ();
    auto ownsFocus = [ & ]
    {
        auto* focus = QApplication::focusWidget ();
        return ring.isActiveWindow () && focus && ( focus == &ring || ring.isAncestorOf ( focus ) );
    };
    while ( !ownsFocus () && wait.elapsed () < 10000 )
        QTest::qWait ( 20 );
    if ( !ownsFocus () )
    {
        qCritical () << "Standalone ring lacks actual keyboard focus" << QApplication::activeWindow ()
                     << QApplication::focusWidget ();
        return 41;
    }
    QTest::keyClick ( QApplication::focusWidget (), Qt::Key_1 );
    if ( selected != QStringLiteral ( "Mute" ) || ring.isVisible () )
        return 42;
    qInfo ( "Standalone Ring acquired real window/keyboard focus and completed selection." );
    return 0;
}
#endif

} // namespace

int main ( int argc, char** argv )
{
    for ( int i = 1; i < argc; ++i )
    {
        const std::string_view arg ( argv[ i ] );
        if ( arg == "--version" || arg == "-v" )
        {
            std::puts ( "logi-options-open " LOGI_OPEN_VERSION );
            return 0;
        }
        if ( arg == "--help" || arg == "-h" )
        {
            std::puts (
                "Usage: logi-options-open [options]\n"
                "  --tray                    Start minimized in the system tray (falls back if unavailable)\n"
                "  --config <path>           Use an explicit mappings.ini path\n"
                "  --ring <path> [--folder]  Open the Actions Ring standalone menu\n"
                "  --self-test               Run offline GUI/widget self-tests\n"
                "  -h, --help                Show this help message and exit\n"
                "  -v, --version             Show version information and exit"
            );
            return 0;
        }
    }
    QApplication application ( argc, argv );
    const auto   families = QFontDatabase::families ();
#ifdef Q_OS_WIN
    const QStringList preferred{ QStringLiteral ( "Microsoft YaHei UI" ), QStringLiteral ( "Segoe UI" ) };
#else
    const QStringList preferred{
        QStringLiteral ( "Noto Sans CJK SC" ),
        QStringLiteral ( "Noto Sans" ),
        QStringLiteral ( "DejaVu Sans" )
    };
#endif
    QFont uiFont = application.font ();
    for ( const auto& family : preferred )
        if ( families.contains ( family ) )
        {
            uiFont.setFamily ( family );
            break;
        }
    const auto fontDir = loo_ui::assetDirectory () + QStringLiteral ( "/fonts/" );
    for (
        const auto* file :
        { "BrownLogitechPan-Regular.otf", "BrownLogitechPan-Medium.otf", "BrownLogitechPan-Bold.otf" }
    )
    {
        const auto path = fontDir + QString::fromLatin1 ( file );
        if ( !QFileInfo::exists ( path ) )
            continue;
        const auto id = QFontDatabase::addApplicationFont ( path );
        if ( id < 0 )
            continue;
        const auto names = QFontDatabase::applicationFontFamilies ( id );
        if ( !names.isEmpty () && QString::fromLatin1 ( file ).endsWith ( "Regular.otf" ) )
            uiFont.setFamilies ( QStringList{ names.first (), uiFont.family () } );
    }
    uiFont.setPointSize ( 10 );
    uiFont.setStyleStrategy ( QFont::PreferAntialias );
    application.setFont ( uiFont );
    QCoreApplication::setApplicationName ( QStringLiteral ( "logi-options-open" ) );
#ifdef Q_OS_LINUX
    QGuiApplication::setApplicationDisplayName ( QStringLiteral ( "logi-option-open" ) );
#endif
    QCoreApplication::setApplicationVersion ( QStringLiteral ( LOGI_OPEN_VERSION ) );
#ifdef LOGI_GUI_TEST
    qputenv ( "LOGI_GUI_TRACE", "1" );
    const int result = application.arguments ().contains ( QStringLiteral ( "--standalone-ring" ) )
                         ? standaloneRingTest ()
                         : interactionTests ();
    if ( result )
    {
        std::fprintf ( stderr, "Qt interaction test failed at checkpoint %d\n", result );
        std::fflush ( stderr );
    }
    return result;
#endif
    if ( application.arguments ().contains ( QStringLiteral ( "--self-test" ) ) )
        return selfTest ();
    if ( loo::notice_required () )
    {
        QMessageBox notice (
            QMessageBox::Warning,
            QStringLiteral ( "Third-party experimental software / 第三方实验软件" ),
            QString::fromUtf8 ( loo::notice_text ),
            QMessageBox::NoButton
        );
        notice.setInformativeText ( QStringLiteral (
            "Continue only if you understand these limitations.\n"
            "本软件为第三方非官方项目，与 Logitech "
            "无隶属或认可关系。目前尚不成熟，可能存在错误、配置丢失或自定义按键失效。"
        ) );
        auto* accept =
            notice.addButton ( QStringLiteral ( "I understand — continue / 我已了解并继续" ), QMessageBox::AcceptRole );
        notice.addButton ( QStringLiteral ( "Exit / 退出" ), QMessageBox::RejectRole );
        notice.exec ();
        if ( notice.clickedButton () != accept )
            return 0;
        if ( !loo::accept_notice () )
        {
            QMessageBox::critical (
                nullptr,
                QString::fromLatin1 ( title ),
                QStringLiteral ( "Could not save acknowledgement. No mouse backend was started." )
            );
            return 1;
        }
    }
    const auto arguments = application.arguments ();
    const auto ringIndex = arguments.indexOf ( QStringLiteral ( "--ring" ) );
    if ( ringIndex >= 0 )
    {
        if ( ringIndex + 1 >= arguments.size () )
        {
            qCritical ( "--ring requires a configuration path" );
            return 2;
        }
        const auto folderIndex = arguments.indexOf ( QStringLiteral ( "--folder" ) );
        const auto folder =
            folderIndex >= 0 && folderIndex + 1 < arguments.size () ? arguments[ folderIndex + 1 ] : QString{};
        loo_ui::RingDialog ring ( loo_ui::readRing ( readFile ( arguments[ ringIndex + 1 ] ) ), nullptr, folder );
        if ( !ring.error ().isEmpty () )
        {
            qCritical ( "%s", qPrintable ( ring.error () ) );
            return 2;
        }
        application.setQuitOnLastWindowClosed ( false );
        bool executing = false;
        QObject::connect (
            &ring,
            &QDialog::finished,
            &application,
            [ & ] ( int )
            {
                if ( !executing )
                    application.quit ();
            }
        );
        ring.selected = [ & ] ( const QString& action )
        {
            executing = true;
            auto file = std::make_shared<QTemporaryFile> ();
            if ( !file->open () )
            {
                application.exit ( 1 );
                return;
            }
            const auto content = ( QStringLiteral ( "[hotkeys]\nCtrl+Alt+F10 = " ) + action + '\n' ).toUtf8 ();
            if ( file->write ( content ) != content.size () || !file->flush () )
            {
                application.exit ( 1 );
                return;
            }
            const auto path = file->fileName ();
            file->close ();
            auto* command = new QProcess ( &application );
            loo_ui::platform::prepareProcess ( *command );
            auto cli = loo_ui::platform::cliPath ();
            command->setProgram ( cli );
            command->setArguments ( { QStringLiteral ( "play-actions" ), path } );
            QObject::connect (
                command,
                &QProcess::finished,
                &application,
                [ &, command, file ] ( int code, QProcess::ExitStatus status )
                {
                    if ( status != QProcess::NormalExit || code != 0 )
                    {
                        qCritical ( "%s", command->readAllStandardError ().constData () );
                        application.exit ( status == QProcess::NormalExit ? code : 1 );
                        return;
                    }
                    const auto result  = QJsonDocument::fromJson ( command->readAllStandardOutput () ).object ();
                    const auto outcome = loo_ui::platform::playbackResult ( true, result );
                    if ( outcome == loo_ui::platform::PlaybackResult::Failed )
                    {
                        qCritical ( "The backend did not confirm accepting the selected ring action." );
                        application.exit ( 1 );
                        return;
                    }
                    if ( outcome == loo_ui::platform::PlaybackResult::Attempted )
                        qInfo ( "Ring action attempted; target delivery is unconfirmed." );
                    else if ( outcome == loo_ui::platform::PlaybackResult::Completed )
                        qInfo ( "Ring action completed." );
                    else
                        qInfo (
                            "Ring action #%d queued; execution has not been confirmed.",
                            result.value ( QStringLiteral ( "action_id" ) ).toInt ()
                        );
                    application.exit ( 0 );
                }
            );
            QObject::connect (
                command,
                &QProcess::errorOccurred,
                &application,
                [ &, file ] ( QProcess::ProcessError error )
                {
                    if ( error == QProcess::FailedToStart )
                        application.exit ( 1 );
                }
            );
            QTimer::singleShot (
                150,
                command,
                [ command ]
                {
                    command->start ();
                }
            );
        };
        ring.show ();
        ring.activateWindow ();
        return application.exec ();
    }
    const auto configIndex = arguments.indexOf ( QStringLiteral ( "--config" ) );
    if ( configIndex >= 0 && configIndex + 1 >= arguments.size () )
    {
        qCritical ( "--config requires a configuration path" );
        return 2;
    }
    Window window ( configIndex >= 0 ? QFileInfo ( arguments[ configIndex + 1 ] ).absoluteFilePath () : configPath () );
    window.setWindowIcon ( QIcon ( QStringLiteral ( ":/assets/project.png" ) ) );
    const bool trayMode = arguments.contains ( QStringLiteral ( "--tray" ) );
    if ( !trayMode || !window.enableTray ( true ) )
        window.show ();
    return application.exec ();
}
