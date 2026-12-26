#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QPixmap>
#include <QStandardPaths>

namespace loo_ui
{
// A local installation may supply its own licensed artwork. Public binaries
// remain self-contained and use the project's original embedded artwork.
inline QString assetDirectory ()
{
    const auto portable = QCoreApplication::applicationDirPath () + QStringLiteral ( "/assets" );
    if ( QFileInfo::exists ( portable + QStringLiteral ( "/side.png" ) ) )
        return portable;
    return QStandardPaths::writableLocation ( QStandardPaths::GenericDataLocation )
         + QStringLiteral ( "/logi-options-open/assets" );
}
inline QString assetPath ( const QString& fileName )
{
    const auto local = QDir ( assetDirectory () ).filePath ( fileName );
    if ( QImageReader ( local ).canRead () )
        return local;
    return QStringLiteral ( ":/assets/" ) + fileName;
}
inline QPixmap assetPixmap ( const QString& fileName )
{
    return QPixmap ( assetPath ( fileName ) );
}
} // namespace loo_ui
