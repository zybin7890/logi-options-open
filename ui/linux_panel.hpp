#pragma once

#include "../flow/flow_lan.hpp"
#include "../linux/config_sync_linux.hpp"
#include "../linux/ui_prefs.hpp"
#include "assets.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMetaObject>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRadialGradient>
#include <QSpinBox>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>
#ifdef LOGI_GUI_TEST
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QTest>
#include <sys/file.h>
#endif
#include <functional>
#include <memory>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QWidget>
#include <random>
#include <thread>

namespace loo_ui::linux_panel
{

inline bool sendHudNotification (
    const QString&   title,
    const QString&   body,
    QSystemTrayIcon* tray    = nullptr,
    bool             enabled = true
)
{
    if ( !enabled )
        return false;
    QDBusInterface dbus (
        QStringLiteral ( "org.freedesktop.Notifications" ),
        QStringLiteral ( "/org/freedesktop/Notifications" ),
        QStringLiteral ( "org.freedesktop.Notifications" ),
        QDBusConnection::sessionBus ()
    );
    if ( dbus.isValid () )
    {
        dbus.asyncCall (
            QStringLiteral ( "Notify" ),
            QStringLiteral ( "logi-option-open" ),
            static_cast<quint32> ( 0 ),
            QStringLiteral ( "logi-options-open" ),
            title,
            body,
            QStringList{},
            QVariantMap{},
            3000
        );
        return true;
    }
    if ( tray && tray->isVisible () && QSystemTrayIcon::supportsMessages () )
    {
        tray->showMessage ( title, body, QSystemTrayIcon::Information, 3000 );
        return true;
    }
    if ( QGuiApplication::platformName () != QStringLiteral ( "offscreen" ) )
    {
        if ( QProcess::startDetached (
                 QStringLiteral ( "notify-send" ),
                 { QStringLiteral ( "-a" ),
                     QStringLiteral ( "logi-option-open" ),
                     QStringLiteral ( "-t" ),
                     QStringLiteral ( "3000" ),
                     title,
                     body }
             ) )
        {
            return true;
        }
    }
    return false;
}

class UndersideRender final : public QWidget
{
    QPixmap image_;
    int     activeSlot_{ 1 };

public:
    explicit UndersideRender ( QWidget* parent = nullptr )
        : QWidget ( parent )
        , image_ ( loo_ui::assetPixmap ( QStringLiteral ( "back.png" ) ) )
    {
        setFixedSize ( 268, 396 );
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
        p.translate ( dst.center () + QPointF ( 12, 16 ) );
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
        const QPointF btn ( dst.left () + dst.width () * .425, dst.top () + dst.height () * .748 );
        p.setPen ( QPen ( QColor ( "#00ead0" ), 2.0 ) );
        p.setBrush ( QColor ( 0, 234, 208, 65 ) );
        p.drawEllipse ( btn, 10, 10 );
        if ( activeSlot_ >= 1 && activeSlot_ <= 3 )
        {
            constexpr double xs[ 3 ]{ .382, .425, .468 };
            const QPointF led ( dst.left () + dst.width () * xs[ activeSlot_ - 1 ], dst.top () + dst.height () * .695 );
            p.setPen ( QPen ( QColor ( "#fbfbfb" ), 1.4 ) );
            p.setBrush ( QColor ( 0, 234, 208, 90 ) );
            p.drawEllipse ( led, 6, 6 );
        }
    }
};

class FlowStage final : public QWidget
{
    QString localName_, peerName_, edge_{ QStringLiteral ( "right" ) };
    bool    peerOnline_{ false };

public:
    explicit FlowStage ( QWidget* parent = nullptr )
        : QWidget ( parent )
    {
        setMinimumHeight ( 148 );
        setSizePolicy ( QSizePolicy::Expanding, QSizePolicy::Fixed );
    }
    void setState ( const QString& local, const QString& peer, const QString& edge, bool online )
    {
        localName_  = local;
        peerName_   = peer;
        edge_       = edge;
        peerOnline_ = online;
        update ();
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        const bool vertical = ( edge_ == QStringLiteral ( "top" ) || edge_ == QStringLiteral ( "bottom" ) );
        const int  cw = vertical ? 190 : 196, ch = vertical ? 60 : 112, gap = 18;
        const int  totalW = vertical ? cw : ( cw * 2 + gap ), totalH = vertical ? ( ch * 2 + gap ) : ch;
        const int  ox = ( width () - totalW ) / 2, oy = ( height () - totalH ) / 2;
        QRect      localRect ( ox, oy, cw, ch ), peerRect ( ox, oy, cw, ch );
        if ( edge_ == QStringLiteral ( "right" ) )
            peerRect.translate ( cw + gap, 0 );
        else if ( edge_ == QStringLiteral ( "left" ) )
            localRect.translate ( cw + gap, 0 );
        else if ( edge_ == QStringLiteral ( "bottom" ) )
            peerRect.translate ( 0, ch + gap );
        else
            localRect.translate ( 0, ch + gap );
        auto drawBox = [ & ] ( const QRect& r, const QString& title, const QString& sub, bool primary, bool online )
        {
            p.setBrush ( primary ? QColor ( "#102926" ) : online ? QColor ( "#171717" ) : QColor ( "#121212" ) );
            p.setPen ( QPen (
                primary  ? QColor ( "#00ead0" )
                : online ? QColor ( "#595b5b" )
                         : QColor ( "#3c3c3c" ),
                primary ? 2.0 : 1.2,
                primary || online ? Qt::SolidLine : Qt::DashLine
            ) );
            p.drawRoundedRect ( r, 8, 8 );
            QFont f = p.font ();
            f.setPixelSize ( 14 );
            f.setWeight ( QFont::Bold );
            p.setFont ( f );
            p.setPen ( primary || online ? QColor ( "#fbfbfb" ) : QColor ( "#8c8c8c" ) );
            p.drawText (
                r.adjusted ( 10, 0, -10, -( vertical ? 16 : 22 ) ),
                Qt::AlignCenter,
                p.fontMetrics ().elidedText ( title, Qt::ElideRight, r.width () - 20 )
            );
            f.setPixelSize ( 11 );
            f.setWeight ( QFont::Normal );
            p.setFont ( f );
            p.setPen ( primary ? QColor ( "#00ead0" ) : online ? QColor ( "#79e053" ) : QColor ( "#777777" ) );
            p.drawText ( r.adjusted ( 10, vertical ? 20 : 26, -10, 0 ), Qt::AlignCenter, sub );
        };
        drawBox (
            localRect,
            localName_.isEmpty () ? QStringLiteral ( "本机" ) : localName_,
            QStringLiteral ( "本机 · 在线" ),
            true,
            true
        );
        drawBox (
            peerRect,
            peerName_.isEmpty () ? QStringLiteral ( "未配对电脑" ) : peerName_,
            peerOnline_ ? QStringLiteral ( "已发现 · %1" ).arg ( edge_ ) : QStringLiteral ( "等待发现对端" ),
            false,
            peerOnline_
        );
    }
};

class PairingPage final : public QWidget
{
public:
    using CliRunner         = std::function<void (
        const QString&     key,
        const QStringList& args,
        std::function<void ( bool, const QString&, const QString& )>
    )>;
    using HostSwitchHandler = std::function<void ( unsigned slot )>;

    explicit PairingPage ( CliRunner runner, HostSwitchHandler onHostSwitch, QWidget* parent = nullptr )
        : QWidget ( parent )
        , runner_ ( std::move ( runner ) )
        , onHostSwitch_ ( std::move ( onHostSwitch ) )
    {
        auto* layout = new QVBoxLayout ( this );
        layout->setContentsMargins ( 36, 20, 36, 16 );
        layout->setSpacing ( 14 );

        auto* hero = new QHBoxLayout;
        hero->setSpacing ( 0 );
        hero->addStretch ();
        underside_ = new UndersideRender ( this );
        hero->addWidget ( underside_, 0, Qt::AlignVCenter );

        auto* panel = new QWidget ( this );
        panel->setFixedWidth ( 360 );
        panel->setObjectName ( QStringLiteral ( "easyPanel" ) );
        panel->setStyleSheet (
            QStringLiteral ( "QWidget#easyPanel{background:#000000;border:1px solid #222222;border-radius:6px;}" )
        );
        auto* column = new QVBoxLayout ( panel );
        column->setContentsMargins ( 0, 0, 0, 0 );
        column->setSpacing ( 0 );

        auto* head = new QWidget ( panel );
        head->setObjectName ( QStringLiteral ( "easyHead" ) );
        head->setStyleSheet ( QStringLiteral (
            "QWidget#easyHead{background:#151515;border-top-left-radius:6px;border-top-right-radius:6px;}"
        ) );
        auto* headLayout = new QVBoxLayout ( head );
        headLayout->setContentsMargins ( 24, 18, 24, 16 );
        headLayout->setSpacing ( 4 );
        auto* heading = new QLabel ( QStringLiteral ( "Easy-Switch" ), head );
        heading->setStyleSheet (
            QStringLiteral ( "color:#fbfbfb;font-size:21px;font-weight:700;background:transparent;" )
        );
        auto* guidance = new QLabel (
            QStringLiteral ( "按下鼠标底部 Easy-Switch 按钮，或点击通道切换主机；长按 3 秒进入配对。" ),
            head
        );
        guidance->setWordWrap ( true );
        guidance->setStyleSheet ( QStringLiteral ( "color:#c6c6c6;font-size:12px;background:transparent;" ) );
        headLayout->addWidget ( heading );
        headLayout->addWidget ( guidance );
        column->addWidget ( head );

        for ( unsigned slot = 1; slot <= 3; ++slot )
        {
            auto*      row     = new QWidget ( panel );
            const auto rowName = QStringLiteral ( "easyRow%1" ).arg ( slot );
            row->setObjectName ( rowName );
            row->setStyleSheet (
                slot < 3
                    ? QStringLiteral ( "QWidget#%1{background:#000000;border-bottom:1px solid #181818;}" )
                          .arg ( rowName )
                    : QStringLiteral (
                          "QWidget#%1{background:#000000;border-bottom-left-radius:6px;border-bottom-right-radius:6px;}"
                      )
                          .arg ( rowName )
            );
            auto* line = new QHBoxLayout ( row );
            line->setContentsMargins ( 24, 12, 18, 12 );
            line->setSpacing ( 16 );
            auto* badge = new QLabel ( QString::number ( slot ), row );
            badge->setFixedSize ( 36, 36 );
            badge->setAlignment ( Qt::AlignCenter );
            badge->setStyleSheet (
                slot == 1
                    ? QStringLiteral ( "background:#00ead0;color:#000000;border-radius:18px;font-weight:700;border:0;" )
                    : QStringLiteral (
                          "background:transparent;border:1px solid #595b5b;color:#8c8c8c;border-radius:18px;"
                      )
            );
            auto* btn = new QPushButton ( QStringLiteral ( "主机 %1" ).arg ( slot ), row );
            btn->setObjectName ( QStringLiteral ( "hostSlot%1" ).arg ( slot ) );
            btn->setCursor ( Qt::PointingHandCursor );
            btn->setStyleSheet ( QStringLiteral (
                "QPushButton{text-align:left;background:transparent;border:0;color:#fbfbfb;font-size:14px;font-weight:"
                "600;padding:8px 6px;}QPushButton:hover{color:#00ead0;}"
            ) );
            connect (
                btn,
                &QPushButton::clicked,
                this,
                [ this, slot ]
                {
                    if ( onHostSwitch_ )
                        onHostSwitch_ ( slot );
                }
            );
            line->addWidget ( badge );
            line->addWidget ( btn, 1 );
            row->setMinimumHeight ( 70 );
            slotBadges_.push_back ( badge );
            hostButtons_.push_back ( btn );
            column->addWidget ( row );
        }
        hero->addWidget ( panel, 0, Qt::AlignVCenter );
        hero->addStretch ();
        layout->addLayout ( hero );

        auto* actions    = new QHBoxLayout;
        auto* refreshBtn = new QPushButton ( QStringLiteral ( "刷新接收器与蓝牙状态" ), this );
        refreshBtn->setObjectName ( QStringLiteral ( "refreshPairing" ) );
        auto* btBtn = new QPushButton ( QStringLiteral ( "打开蓝牙配对设置" ), this );
        btBtn->setObjectName ( QStringLiteral ( "openBluetoothPair" ) );
        auto* boltOpenBtn = new QPushButton ( QStringLiteral ( "开启 Bolt 配对锁 (30s)" ), this );
        boltOpenBtn->setObjectName ( QStringLiteral ( "openBoltPairLock" ) );
        actions->addWidget ( refreshBtn );
        actions->addWidget ( btBtn );
        actions->addWidget ( boltOpenBtn );
        actions->addStretch ();
        layout->addLayout ( actions );

        summary_ = new QListWidget ( this );
        summary_->setObjectName ( QStringLiteral ( "pairingList" ) );
        summary_->setStyleSheet (
            QStringLiteral ( "QListWidget{background:#0b0b0b;border:1px solid #242424;border-radius:6px;padding:6px;}" )
        );
        summary_->setMinimumHeight ( 100 );
        layout->addWidget ( summary_, 1 );

        status_ = new QLabel ( QStringLiteral ( "点击“刷新接收器与蓝牙状态”读取 Bolt 槽位与本机蓝牙设备。" ), this );
        status_->setObjectName ( QStringLiteral ( "pairingStatus" ) );
        status_->setStyleSheet ( QStringLiteral ( "color:#c6c6c6;font-size:12px;" ) );
        status_->setWordWrap ( true );
        layout->addWidget ( status_ );

        connect (
            refreshBtn,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                refresh ();
            }
        );
        connect (
            btBtn,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runner_ )
                    return;
                runner_ (
                    QStringLiteral ( "bluetooth-pair" ),
                    { QStringLiteral ( "bluetooth-pair" ) },
                    [ this ] ( bool ok, const QString& out, const QString& err )
                    {
                        status_->setText (
                            ok ? QStringLiteral ( "已打开系统蓝牙配对界面：" ) + out
                               : ( err.isEmpty () ? QStringLiteral ( "无法启动系统蓝牙设置。" ) : err )
                        );
                    }
                );
            }
        );
        connect (
            boltOpenBtn,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runner_ )
                    return;
                runner_ (
                    QStringLiteral ( "bolt-pair-open" ),
                    { QStringLiteral ( "bolt-pair-open" ), QStringLiteral ( "30" ) },
                    [ this ] ( bool ok, const QString&, const QString& err )
                    {
                        status_->setText (
                            ok ? QStringLiteral ( "Bolt 接收器配对锁已开启 30 秒，请长按鼠标 Easy-Switch 按钮。" )
                               : ( err.isEmpty () ? QStringLiteral ( "开启 Bolt 配对锁失败。" ) : err )
                        );
                    }
                );
            }
        );
    }

    void refresh ()
    {
        if ( !runner_ )
            return;
        runner_ (
            QStringLiteral ( "pairing-status" ),
            { QStringLiteral ( "pairing-status" ) },
            [ this ] ( bool ok, const QString& out, const QString& err )
            {
                if ( !ok )
                {
                    status_->setText ( err.isEmpty () ? QStringLiteral ( "读取配对状态失败。" ) : err );
                    return;
                }
                const auto doc = QJsonDocument::fromJson ( out.toUtf8 () );
                if ( !doc.isObject () )
                {
                    status_->setText ( QStringLiteral ( "配对状态 JSON 解析失败。" ) );
                    return;
                }
                applySnapshot ( doc.object () );
            }
        );
    }

    void applySnapshot ( const QJsonObject& obj )
    {
        summary_->clear ();
        const auto hosts = obj.value ( QStringLiteral ( "host_slots" ) ).toArray ();
        for ( int i = 0; i < 3; ++i )
        {
            auto* btn = hostButtons_[ i ];
            btn->setText ( QStringLiteral ( "主机 %1" ).arg ( i + 1 ) );
        }
        int activeSlot = 1;
        for ( const auto& val : hosts )
        {
            const auto    h         = val.toObject ();
            const int     slot      = h.value ( QStringLiteral ( "slot" ) ).toInt ();
            const bool    current   = h.value ( QStringLiteral ( "current" ) ).toBool ();
            const auto    pairedVal = h.value ( QStringLiteral ( "paired" ) );
            const QString state = current ? QStringLiteral ( "当前" )
                                          : ( pairedVal.isBool () ? ( pairedVal.toBool () ? QStringLiteral ( "已配对" )
                                                                                          : QStringLiteral ( "空闲" ) )
                                                                  : QStringLiteral ( "未知" ) );
            if ( slot >= 1 && slot <= 3 )
            {
                hostButtons_[ slot - 1 ]->setText ( QStringLiteral ( "主机 %1 (%2)" ).arg ( slot ).arg ( state ) );
                slotBadges_[ slot - 1 ]->setStyleSheet (
                    current ? QStringLiteral (
                                  "background:#00ead0;color:#000000;border-radius:18px;font-weight:700;border:0;"
                              )
                            : QStringLiteral (
                                  "background:transparent;border:1px solid #595b5b;color:#8c8c8c;border-radius:18px;"
                              )
                );
                if ( current )
                    activeSlot = slot;
            }
            summary_->addItem ( QStringLiteral ( "[Easy-Switch 槽位 %1] %2" ).arg ( slot ).arg ( state ) );
        }
        if ( underside_ )
            underside_->setActiveSlot ( activeSlot );
        const auto receivers = obj.value ( QStringLiteral ( "receivers" ) ).toArray ();
        for ( const auto& val : receivers )
        {
            const auto r = val.toObject ();
            summary_->addItem ( QStringLiteral ( "[接收器] %1 (%2) FW %3" )
                    .arg (
                        r.value ( QStringLiteral ( "kind" ) ).toString (),
                        r.value ( QStringLiteral ( "product" ) ).toString (),
                        r.value ( QStringLiteral ( "firmware" ) ).toString ( QStringLiteral ( "-" ) )
                    ) );
            for ( const auto& sv : r.value ( QStringLiteral ( "slots" ) ).toArray () )
            {
                const auto s = sv.toObject ();
                summary_->addItem ( QStringLiteral ( "  └ 槽位 %1: %2 (SN %3)" )
                        .arg ( s.value ( QStringLiteral ( "slot" ) ).toInt () )
                        .arg (
                            s.value ( QStringLiteral ( "name" ) ).toString (),
                            s.value ( QStringLiteral ( "serial" ) ).toString ( QStringLiteral ( "-" ) )
                        ) );
            }
        }
        const auto bt = obj.value ( QStringLiteral ( "bluetooth" ) ).toArray ();
        for ( const auto& bv : bt )
        {
            const auto b = bv.toObject ();
            summary_->addItem ( QStringLiteral ( "[蓝牙] %1 (%2) · %3%4" )
                    .arg (
                        b.value ( QStringLiteral ( "name" ) ).toString (),
                        b.value ( QStringLiteral ( "address" ) ).toString (),
                        b.value ( QStringLiteral ( "connected" ) ).toBool () ? QStringLiteral ( "已连接" )
                                                                             : QStringLiteral ( "未连接" ),
                        b.value ( QStringLiteral ( "paired" ) ).toBool () ? QStringLiteral ( " · 已配对" ) : QString{}
                    ) );
        }
        if ( summary_->count () == 0 )
            summary_->addItem ( QStringLiteral ( "未检测到 Bolt 接收器或蓝牙设备。" ) );
        const auto note = obj.value ( QStringLiteral ( "note" ) ).toString ();
        status_->setText ( note.isEmpty () ? QStringLiteral ( "已更新 Bolt 接收器与蓝牙状态。" ) : note );
    }

private:
    CliRunner           runner_;
    HostSwitchHandler   onHostSwitch_;
    UndersideRender*    underside_{};
    QList<QLabel*>      slotBadges_;
    QList<QPushButton*> hostButtons_;
    QListWidget*        summary_{};
    QLabel*             status_{};
};

class FlowPage final : public QWidget
{
public:
    using NotifyHandler    = std::function<void ( const QString&, const QString& )>;
    using SavePrefsHandler = std::function<void ( const loo_linux::UiPrefs& )>;

    explicit FlowPage (
        loo_linux::UiPrefs prefs,
        NotifyHandler      onNotify,
        SavePrefsHandler   onSavePrefs,
        QWidget*           parent = nullptr
    )
        : QWidget ( parent )
        , prefs_ ( std::move ( prefs ) )
        , onNotify_ ( std::move ( onNotify ) )
        , onSavePrefs_ ( std::move ( onSavePrefs ) )
    {
        auto* layout = new QVBoxLayout ( this );
        layout->setContentsMargins ( 48, 22, 48, 20 );
        layout->setSpacing ( 12 );

        auto* title = new QLabel ( QStringLiteral ( "Flow · 局域网发现与剪贴板同步" ), this );
        title->setStyleSheet ( QStringLiteral ( "font-size:22px;font-weight:700;color:#fbfbfb;" ) );
        layout->addWidget ( title );

        auto* info = new QLabel (
            QStringLiteral (
                "使用与 Windows 原生版兼容的 Flow 协议（UDP 59836 局域网发现 + TCP HMAC-SHA256 校验帧）。"
                "两端配置相同 PIN 后即可自动发现、Ping 连通性并同步 UTF-8 剪贴板。"
            ),
            this
        );
        info->setStyleSheet ( QStringLiteral ( "color:#c6c6c6;font-size:13px;" ) );
        info->setWordWrap ( true );
        layout->addWidget ( info );

        stage_ = new FlowStage ( this );
        stage_->setState (
            QString::fromStdString ( loo_flow::local_computer_name_utf8 () ),
            QString::fromStdString ( prefs_.flow_peer_host ),
            QString::fromStdString ( prefs_.flow_peer_edge ),
            !prefs_.flow_peer_host.empty ()
        );
        layout->addWidget ( stage_ );

        auto* card = new QWidget ( this );
        card->setObjectName ( QStringLiteral ( "flowConfigCard" ) );
        card->setStyleSheet (
            QStringLiteral ( "QWidget#flowConfigCard{background:#000000;border:1px solid #262626;border-radius:8px;}" )
        );
        auto* form = new QFormLayout ( card );
        form->setContentsMargins ( 20, 16, 20, 16 );
        form->setVerticalSpacing ( 10 );

        pinEdit_ = new QLineEdit ( QString::fromStdString ( prefs_.flow_pin ), this );
        pinEdit_->setObjectName ( QStringLiteral ( "flowPin" ) );
        pinEdit_->setPlaceholderText ( QStringLiteral ( "输入或生成共享 PIN（例如 LOGI2026）" ) );
        pinEdit_->setEchoMode ( QLineEdit::Password );

        auto* pinRow = new QHBoxLayout;
        auto* genPin = new QPushButton ( QStringLiteral ( "生成随机 PIN" ), this );
        genPin->setObjectName ( QStringLiteral ( "generateFlowPin" ) );
        auto* showPin = new QPushButton ( QStringLiteral ( "显示/隐藏" ), this );
        showPin->setObjectName ( QStringLiteral ( "toggleFlowPinVisibility" ) );
        pinRow->addWidget ( pinEdit_, 1 );
        pinRow->addWidget ( genPin );
        pinRow->addWidget ( showPin );
        form->addRow ( QStringLiteral ( "共享 PIN" ), pinRow );

        auto* portRow = new QHBoxLayout;
        localPort_    = new QSpinBox ( this );
        localPort_->setRange ( 1024, 65535 );
        localPort_->setValue ( static_cast<int> ( prefs_.flow_port ) );
        udpPort_ = new QSpinBox ( this );
        udpPort_->setRange ( 1024, 65535 );
        udpPort_->setValue ( static_cast<int> ( prefs_.flow_udp_port ) );
        portRow->addWidget ( new QLabel ( QStringLiteral ( "TCP:" ), this ) );
        portRow->addWidget ( localPort_ );
        portRow->addWidget ( new QLabel ( QStringLiteral ( "UDP 发现:" ), this ) );
        portRow->addWidget ( udpPort_ );
        form->addRow ( QStringLiteral ( "本机监听端口" ), portRow );

        auto* peerRow = new QHBoxLayout;
        peerHost_     = new QLineEdit ( QString::fromStdString ( prefs_.flow_peer_host ), this );
        peerHost_->setObjectName ( QStringLiteral ( "flowPeerHost" ) );
        peerHost_->setPlaceholderText ( QStringLiteral ( "对端 IP，例如 192.168.1.20 或 127.0.0.1" ) );
        peerPort_ = new QSpinBox ( this );
        peerPort_->setRange ( 1, 65535 );
        peerPort_->setValue ( static_cast<int> ( prefs_.flow_peer_port ) );
        peerEdge_ = new QComboBox ( this );
        peerEdge_->addItems (
            { QStringLiteral ( "right" ),
                QStringLiteral ( "left" ),
                QStringLiteral ( "top" ),
                QStringLiteral ( "bottom" ) }
        );
        peerEdge_->setCurrentText ( QString::fromStdString ( prefs_.flow_peer_edge ) );
        peerRow->addWidget ( peerHost_, 1 );
        peerRow->addWidget ( peerPort_ );
        peerRow->addWidget ( peerEdge_ );
        form->addRow ( QStringLiteral ( "目标对端" ), peerRow );

        shareClipCheck_ = new QCheckBox ( QStringLiteral ( "复制文本时自动同步剪贴板到对端" ), this );
        shareClipCheck_->setObjectName ( QStringLiteral ( "flowShareClipboard" ) );
        shareClipCheck_->setChecked ( prefs_.flow_share_clipboard );
        form->addRow ( shareClipCheck_ );
        layout->addWidget ( card );

        auto* controls = new QHBoxLayout;
        toggleBtn_     = new QPushButton ( QStringLiteral ( "开启 Flow 服务" ), this );
        toggleBtn_->setObjectName ( QStringLiteral ( "toggleFlowService" ) );
        discoverBtn_ = new QPushButton ( QStringLiteral ( "广播发现" ), this );
        discoverBtn_->setObjectName ( QStringLiteral ( "discoverFlowPeers" ) );
        pingBtn_ = new QPushButton ( QStringLiteral ( "Ping 对端" ), this );
        pingBtn_->setObjectName ( QStringLiteral ( "pingFlowPeer" ) );
        syncClipBtn_ = new QPushButton ( QStringLiteral ( "立即发送剪贴板" ), this );
        syncClipBtn_->setObjectName ( QStringLiteral ( "sendFlowClipboard" ) );
        controls->addWidget ( toggleBtn_ );
        controls->addWidget ( discoverBtn_ );
        controls->addWidget ( pingBtn_ );
        controls->addWidget ( syncClipBtn_ );
        controls->addStretch ();
        layout->addLayout ( controls );

        peersList_ = new QListWidget ( this );
        peersList_->setObjectName ( QStringLiteral ( "flowPeersList" ) );
        peersList_->setMinimumHeight ( 110 );
        layout->addWidget ( peersList_, 1 );

        status_ = new QLabel ( QStringLiteral ( "Flow 服务未启动" ), this );
        status_->setObjectName ( QStringLiteral ( "flowStatus" ) );
        status_->setWordWrap ( true );
        layout->addWidget ( status_ );

        connect (
            genPin,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                static constexpr char chars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
                std::random_device    rd;
                QString               pin;
                for ( int i = 0; i < 12; ++i )
                    pin.append ( QLatin1Char ( chars[ rd () % ( sizeof ( chars ) - 1 ) ] ) );
                pinEdit_->setText ( pin );
                saveCurrentPrefs ();
            }
        );
        connect (
            showPin,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                pinEdit_->setEchoMode (
                    pinEdit_->echoMode () == QLineEdit::Password ? QLineEdit::Normal : QLineEdit::Password
                );
            }
        );
        connect (
            toggleBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( controller_.running () )
                    stopService ();
                else
                    startService ();
            }
        );
        connect (
            discoverBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !controller_.running () )
                {
                    status_->setText ( QStringLiteral ( "请先开启 Flow 服务。" ) );
                    return;
                }
                controller_.broadcast_presence ( static_cast<unsigned> ( udpPort_->value () ) );
                status_->setText ( QStringLiteral ( "已发送局域网发现广播（UDP %1）。" ).arg ( udpPort_->value () ) );
            }
        );
        connect (
            pingBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto     host = peerHost_->text ().trimmed ().toStdString ();
                const unsigned port = static_cast<unsigned> ( peerPort_->value () );
                const auto     pin  = pinEdit_->text ().trimmed ().toStdString ();
                if ( host.empty () || pin.empty () )
                {
                    status_->setText ( QStringLiteral ( "请输入对端 IP 与共享 PIN。" ) );
                    return;
                }
                const bool ok = controller_.ping_peer ( host, port, pin, 800 );
                status_->setText (
                    ok ? QStringLiteral ( "Ping %1:%2 成功（HMAC 校验通过）。" )
                             .arg ( QString::fromStdString ( host ) )
                             .arg ( port )
                       : QStringLiteral ( "Ping %1:%2 失败或 PIN 不匹配。" )
                             .arg ( QString::fromStdString ( host ) )
                             .arg ( port )
                );
            }
        );
        connect (
            syncClipBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                sendClipboardText ( QApplication::clipboard ()->text () );
            }
        );
        connect (
            peersList_,
            &QListWidget::itemClicked,
            this,
            [ this ] ( QListWidgetItem* item )
            {
                const auto parts = item->data ( Qt::UserRole ).toStringList ();
                if ( parts.size () == 2 )
                {
                    peerHost_->setText ( parts[ 0 ] );
                    peerPort_->setValue ( parts[ 1 ].toInt () );
                }
            }
        );
        connect (
            peerEdge_,
            &QComboBox::currentTextChanged,
            this,
            [ this ] ( const QString& edge )
            {
                if ( stage_ )
                    stage_->setState (
                        QString::fromStdString ( loo_flow::local_computer_name_utf8 () ),
                        peerHost_->text ().trimmed (),
                        edge,
                        !controller_.discovered_peers ().empty () || !peerHost_->text ().trimmed ().isEmpty ()
                    );
            }
        );
        connect (
            peerHost_,
            &QLineEdit::textChanged,
            this,
            [ this ] ( const QString& host )
            {
                if ( stage_ )
                    stage_->setState (
                        QString::fromStdString ( loo_flow::local_computer_name_utf8 () ),
                        host.trimmed (),
                        peerEdge_->currentText (),
                        !controller_.discovered_peers ().empty () || !host.trimmed ().isEmpty ()
                    );
            }
        );
        connect (
            shareClipCheck_,
            &QCheckBox::toggled,
            this,
            [ this ]
            {
                saveCurrentPrefs ();
            }
        );
        connect (
            QApplication::clipboard (),
            &QClipboard::dataChanged,
            this,
            [ this ]
            {
                if ( !controller_.running () || !shareClipCheck_->isChecked () )
                    return;
                const auto* mime = QApplication::clipboard ()->mimeData ();
                if ( !mime || !mime->hasText () || mime->hasUrls () )
                    return;
                const auto text = mime->text ();
                if ( text.isEmpty () || text == lastClipboard_ )
                    return;
                sendClipboardText ( text );
            }
        );

        discoveryTimer_.setInterval ( 5000 );
        connect (
            &discoveryTimer_,
            &QTimer::timeout,
            this,
            [ this ]
            {
                if ( controller_.running () )
                    controller_.broadcast_presence ( static_cast<unsigned> ( udpPort_->value () ) );
            }
        );
    }

    ~FlowPage () override
    {
        controller_.stop ();
    }

    void updatePrefs ( const loo_linux::UiPrefs& prefs )
    {
        prefs_ = prefs;
        pinEdit_->setText ( QString::fromStdString ( prefs_.flow_pin ) );
        localPort_->setValue ( static_cast<int> ( prefs_.flow_port ) );
        udpPort_->setValue ( static_cast<int> ( prefs_.flow_udp_port ) );
        peerHost_->setText ( QString::fromStdString ( prefs_.flow_peer_host ) );
        peerPort_->setValue ( static_cast<int> ( prefs_.flow_peer_port ) );
        peerEdge_->setCurrentText ( QString::fromStdString ( prefs_.flow_peer_edge ) );
        shareClipCheck_->setChecked ( prefs_.flow_share_clipboard );
    }

private:
    void saveCurrentPrefs ()
    {
        prefs_.flow_enabled         = controller_.running ();
        prefs_.flow_pin             = pinEdit_->text ().trimmed ().toStdString ();
        prefs_.flow_port            = static_cast<unsigned> ( localPort_->value () );
        prefs_.flow_udp_port        = static_cast<unsigned> ( udpPort_->value () );
        prefs_.flow_peer_host       = peerHost_->text ().trimmed ().toStdString ();
        prefs_.flow_peer_port       = static_cast<unsigned> ( peerPort_->value () );
        prefs_.flow_peer_edge       = peerEdge_->currentText ().toStdString ();
        prefs_.flow_share_clipboard = shareClipCheck_->isChecked ();
        if ( onSavePrefs_ )
            onSavePrefs_ ( prefs_ );
    }

    bool startService ()
    {
        const auto pin = pinEdit_->text ().trimmed ().toStdString ();
        if ( pin.empty () )
        {
            status_->setText ( QStringLiteral ( "请先输入或生成共享 PIN。" ) );
            return false;
        }
        loo_flow::Controller::Callbacks cb;
        cb.on_clipboard = [ this ] ( const std::string& utf8 )
        {
            const auto qtext = QString::fromUtf8 ( utf8.data (), static_cast<int> ( utf8.size () ) );
            QMetaObject::invokeMethod (
                this,
                [ this, qtext ]
                {
                    lastClipboard_ = qtext;
                    QApplication::clipboard ()->setText ( qtext );
                    status_->setText (
                        QStringLiteral ( "已接收来自 Flow 对端的剪贴板文本（%1 字符）。" ).arg ( qtext.size () )
                    );
                },
                Qt::QueuedConnection
            );
        };
        cb.on_edge_enter = [ this ] ( const loo_flow::EdgeEvent& ev )
        {
            const auto qtext =
                QString::fromUtf8 ( ev.clipboard_utf8.data (), static_cast<int> ( ev.clipboard_utf8.size () ) );
            const auto peerName = QString::fromUtf8 ( ev.peer_name.data (), static_cast<int> ( ev.peer_name.size () ) );
            QMetaObject::invokeMethod (
                this,
                [ this, qtext, peerName ]
                {
                    if ( !qtext.isEmpty () )
                    {
                        lastClipboard_ = qtext;
                        QApplication::clipboard ()->setText ( qtext );
                    }
                    status_->setText ( QStringLiteral ( "Flow 切换接入：来自 %1" ).arg ( peerName ) );
                    if ( onNotify_ )
                        onNotify_ ( QStringLiteral ( "Flow 跨机接入" ), QStringLiteral ( "来自 %1" ).arg ( peerName ) );
                },
                Qt::QueuedConnection
            );
        };
        cb.on_discovered = [ this ] ( const loo_flow::DiscoveredPeer& )
        {
            QMetaObject::invokeMethod (
                this,
                [ this ]
                {
                    refreshDiscoveredList ();
                },
                Qt::QueuedConnection
            );
        };

        const auto hostName = loo_flow::local_computer_name_utf8 ();
        const bool ok       = controller_.start (
            static_cast<unsigned> ( localPort_->value () ),
            pin,
            hostName,
            hostName,
            1920,
            1080,
            std::move ( cb ),
            true,
            static_cast<unsigned> ( udpPort_->value () )
        );
        if ( !ok )
        {
            status_->setText ( QStringLiteral ( "启动 Flow 服务失败，请检查端口 %1 / %2 是否被占用。" )
                    .arg ( localPort_->value () )
                    .arg ( udpPort_->value () ) );
            return false;
        }
        toggleBtn_->setText ( QStringLiteral ( "停止 Flow 服务" ) );
        pinEdit_->setEnabled ( false );
        localPort_->setEnabled ( false );
        udpPort_->setEnabled ( false );
        discoveryTimer_.start ();
        controller_.broadcast_presence ( static_cast<unsigned> ( udpPort_->value () ) );
        status_->setText ( QStringLiteral ( "Flow 服务已启动（TCP %1 · UDP %2）" )
                .arg ( controller_.bound_port () )
                .arg ( controller_.bound_udp_port () ) );
        saveCurrentPrefs ();
        return true;
    }

    void stopService ()
    {
        discoveryTimer_.stop ();
        controller_.stop ();
        toggleBtn_->setText ( QStringLiteral ( "开启 Flow 服务" ) );
        pinEdit_->setEnabled ( true );
        localPort_->setEnabled ( true );
        udpPort_->setEnabled ( true );
        status_->setText ( QStringLiteral ( "Flow 服务已停止" ) );
        saveCurrentPrefs ();
    }

    void refreshDiscoveredList ()
    {
        peersList_->clear ();
        for ( const auto& peer : controller_.discovered_peers () )
        {
            const auto label = QStringLiteral ( "%1 (%2:%3 · %4x%5)" )
                                   .arg (
                                       QString::fromUtf8 ( peer.name.data (), static_cast<int> ( peer.name.size () ) ),
                                       QString::fromUtf8 ( peer.host.data (), static_cast<int> ( peer.host.size () ) )
                                   )
                                   .arg ( peer.port )
                                   .arg ( peer.screen_width )
                                   .arg ( peer.screen_height );
            auto*      item  = new QListWidgetItem ( label, peersList_ );
            item->setData (
                Qt::UserRole,
                QStringList{
                    QString::fromUtf8 ( peer.host.data (), static_cast<int> ( peer.host.size () ) ),
                    QString::number ( peer.port )
                }
            );
            if ( peerHost_->text ().trimmed ().isEmpty () )
            {
                peerHost_->setText ( QString::fromUtf8 ( peer.host.data (), static_cast<int> ( peer.host.size () ) ) );
                peerPort_->setValue ( static_cast<int> ( peer.port ) );
            }
        }
    }

    void sendClipboardText ( const QString& text )
    {
        if ( text.isEmpty () )
            return;
        const auto pin  = pinEdit_->text ().trimmed ().toStdString ();
        auto       host = peerHost_->text ().trimmed ().toStdString ();
        unsigned   port = static_cast<unsigned> ( peerPort_->value () );
        if ( host.empty () )
        {
            const auto peers = controller_.discovered_peers ();
            if ( !peers.empty () )
            {
                host = peers.front ().host;
                port = peers.front ().port;
            }
        }
        if ( host.empty () || pin.empty () )
            return;
        loo_flow::PeerConfig peer;
        peer.host       = host;
        peer.port       = port;
        peer.edge       = loo_flow::parse_edge ( peerEdge_->currentText ().toStdString () );
        peer.host_slot  = prefs_.flow_peer_slot;
        lastClipboard_  = text;
        const auto utf8 = text.toUtf8 ();
        const bool ok   = controller_.send_clipboard (
            peer,
            std::string_view ( utf8.constData (), static_cast<std::size_t> ( utf8.size () ) ),
            pin,
            800
        );
        status_->setText (
            ok ? QStringLiteral ( "已向 %1:%2 同步剪贴板（%3 字符）。" )
                     .arg ( QString::fromStdString ( host ) )
                     .arg ( port )
                     .arg ( text.size () )
               : QStringLiteral ( "向 %1:%2 同步剪贴板失败。" ).arg ( QString::fromStdString ( host ) ).arg ( port )
        );
    }

    loo_linux::UiPrefs   prefs_;
    NotifyHandler        onNotify_;
    SavePrefsHandler     onSavePrefs_;
    loo_flow::Controller controller_;
    QLineEdit *          pinEdit_{}, *peerHost_{};
    QSpinBox *           localPort_{}, *udpPort_{}, *peerPort_{};
    QComboBox*           peerEdge_{};
    QCheckBox*           shareClipCheck_{};
    QPushButton *        toggleBtn_{}, *discoverBtn_{}, *pingBtn_{}, *syncClipBtn_{};
    FlowStage*           stage_{};
    QListWidget*         peersList_{};
    QLabel*              status_{};
    QTimer               discoveryTimer_;
    QString              lastClipboard_;
};

class CloudSyncGroup final : public QGroupBox
{
public:
    using SnapshotFn = std::function<QJsonObject ()>;
    using BusyFn     = std::function<bool ()>;
    using DownloadFn = std::function<void (
        const loo_linux::config_sync::Options&                    options,
        const loo_linux::config_sync::SyncResult&                 result,
        std::span<const unsigned char>                            localBefore,
        std::function<void ( bool ok, const QString& statusMsg )> done
    )>;

    explicit CloudSyncGroup (
        std::filesystem::path mappingPath,
        bool                  runtime,
        SnapshotFn            snapshotFn,
        BusyFn                busyFn,
        DownloadFn            onDownload,
        QWidget*              parent = nullptr
    )
        : QGroupBox ( QStringLiteral ( "设置同步 · settings.logi" ), parent )
        , mappingPath_ ( std::move ( mappingPath ) )
        , runtime_ ( runtime )
        , snapshotFn_ ( std::move ( snapshotFn ) )
        , busyFn_ ( std::move ( busyFn ) )
        , onDownload_ ( std::move ( onDownload ) )
    {
        setObjectName ( QStringLiteral ( "cloudSyncGroup" ) );
        auto* root = new QVBoxLayout ( this );
        root->setSpacing ( 10 );

        auto* form = new QFormLayout;
        form->setVerticalSpacing ( 8 );

        providerCombo_ = new QComboBox ( this );
        providerCombo_->setObjectName ( QStringLiteral ( "cloudProvider" ) );
        providerCombo_->addItem ( QStringLiteral ( "OneDrive · 已同步目录" ) );
        providerCombo_->addItem ( QStringLiteral ( "Google Drive · 已同步目录" ) );
        providerCombo_->addItem ( QStringLiteral ( "本地或挂载目录" ) );
        providerCombo_->setCurrentIndex ( 2 );
        form->addRow ( QStringLiteral ( "同步服务" ), providerCombo_ );

        folderWidget_   = new QWidget ( this );
        auto* folderRow = new QHBoxLayout ( folderWidget_ );
        folderRow->setContentsMargins ( 0, 0, 0, 0 );
        folderEdit_ = new QLineEdit ( folderWidget_ );
        folderEdit_->setObjectName ( QStringLiteral ( "cloudFolder" ) );
        folderEdit_->setPlaceholderText ( QStringLiteral ( "选择已同步或挂载的目录" ) );
        auto* browseBtn = new QPushButton ( QStringLiteral ( "浏览" ), folderWidget_ );
        browseBtn->setObjectName ( QStringLiteral ( "cloudBrowseFolder" ) );
        folderRow->addWidget ( folderEdit_, 1 );
        folderRow->addWidget ( browseBtn );
        form->addRow ( QStringLiteral ( "同步目录" ), folderWidget_ );

        auto* note = new QLabel (
            QStringLiteral ( "仅同步设备参数和通用按键。应用配置、宏、路径和账户信息保留在本机。" ),
            this
        );
        note->setWordWrap ( true );
        form->addRow ( note );
        autoCheck_ = new QCheckBox ( QStringLiteral ( "每分钟自动同步" ), this );
        autoCheck_->setObjectName ( QStringLiteral ( "cloudAutoSync" ) );
        form->addRow ( autoCheck_ );
        root->addLayout ( form );

        auto* actions = new QHBoxLayout;
        syncBtn_      = new QPushButton ( QStringLiteral ( "立即同步" ), this );
        syncBtn_->setObjectName ( QStringLiteral ( "cloudSyncNow" ) );
        saveBtn_ = new QPushButton ( QStringLiteral ( "保存目录" ), this );
        saveBtn_->setObjectName ( QStringLiteral ( "cloudSaveOptions" ) );
        useLocalBtn_ = new QPushButton ( QStringLiteral ( "使用本机版本" ), this );
        useLocalBtn_->setObjectName ( QStringLiteral ( "cloudUseLocal" ) );
        useRemoteBtn_ = new QPushButton ( QStringLiteral ( "使用同步目录版本" ), this );
        useRemoteBtn_->setObjectName ( QStringLiteral ( "cloudUseRemote" ) );
        useLocalBtn_->setVisible ( false );
        useRemoteBtn_->setVisible ( false );
        actions->addWidget ( syncBtn_ );
        actions->addWidget ( saveBtn_ );
        actions->addWidget ( useLocalBtn_ );
        actions->addWidget ( useRemoteBtn_ );
        actions->addStretch ();
        root->addLayout ( actions );

        status_ = new QLabel ( QStringLiteral ( "尚未同步" ), this );
        status_->setObjectName ( QStringLiteral ( "cloudStatus" ) );
        status_->setWordWrap ( true );
        root->addWidget ( status_ );

        if ( runtime_ )
        {
            try
            {
                savedOptions_ = loo_linux::config_sync::load_options ( mappingPath_ );
            }
            catch ( const std::exception& e )
            {
                status_->setText ( QString::fromUtf8 ( e.what () ) );
            }
        }
        if ( savedOptions_.provider != loo_linux::config_sync::Provider::onedrive
             || !savedOptions_.folder.is_absolute () )
            savedOptions_ = {};
        folderEdit_->setText ( QString::fromStdString ( savedOptions_.folder.string () ) );
        autoCheck_->setChecked ( savedOptions_.automatic );

        autoTimer_.setInterval ( 60000 );
        connect (
            &autoTimer_,
            &QTimer::timeout,
            this,
            [ this ]
            {
                if ( runtime_ && savedOptions_.automatic && !running_ && !conflict_ )
                {
                    startSync ( loo_linux::config_sync::Mode::sync, true );
                }
            }
        );
        if ( runtime_ && savedOptions_.automatic )
            autoTimer_.start ();

        connect (
            providerCombo_,
            &QComboBox::currentIndexChanged,
            this,
            [ this ]
            {
                conflict_ = false;
                useLocalBtn_->setVisible ( false );
                useRemoteBtn_->setVisible ( false );
                folderEdit_->clear ();
                autoTimer_.stop ();
                QSignalBlocker guard ( autoCheck_ );
                autoCheck_->setChecked ( false );
            }
        );
        connect (
            folderEdit_,
            &QLineEdit::textChanged,
            this,
            [ this ]
            {
                autoTimer_.stop ();
                useLocalBtn_->hide ();
                useRemoteBtn_->hide ();
                conflict_ = false;
                QSignalBlocker guard ( autoCheck_ );
                autoCheck_->setChecked ( false );
            }
        );
        connect (
            browseBtn,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                const auto dir = QFileDialog::getExistingDirectory ( this, QStringLiteral ( "选择同步根目录" ) );
                if ( !dir.isEmpty () )
                    folderEdit_->setText ( dir );
            }
        );
        connect (
            saveBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runtime_ )
                    return;
                try
                {
                    saveFieldsToDisk ();
                    status_->setText ( QStringLiteral ( "同步目录已保存。" ) );
                }
                catch ( const std::exception& e )
                {
                    status_->setText ( QString::fromUtf8 ( e.what () ) );
                }
            }
        );
        connect (
            autoCheck_,
            &QCheckBox::toggled,
            this,
            [ this ] ( bool )
            {
                if ( !runtime_ )
                    return;
                try
                {
                    saveFieldsToDisk ();
                }
                catch ( const std::exception& e )
                {
                    status_->setText ( QString::fromUtf8 ( e.what () ) );
                }
            }
        );
        connect (
            syncBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runtime_ )
                    return;
                try
                {
                    saveFieldsToDisk ();
                    startSync ( loo_linux::config_sync::Mode::sync, false );
                }
                catch ( const std::exception& e )
                {
                    status_->setText ( QString::fromUtf8 ( e.what () ) );
                }
            }
        );
        connect (
            useLocalBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runtime_ )
                    return;
                try
                {
                    saveFieldsToDisk ();
                    startSync ( loo_linux::config_sync::Mode::prefer_local, false );
                }
                catch ( const std::exception& e )
                {
                    status_->setText ( QString::fromUtf8 ( e.what () ) );
                }
            }
        );
        connect (
            useRemoteBtn_,
            &QPushButton::clicked,
            this,
            [ this ]
            {
                if ( !runtime_ )
                    return;
                try
                {
                    saveFieldsToDisk ();
                    startSync ( loo_linux::config_sync::Mode::prefer_remote, false );
                }
                catch ( const std::exception& e )
                {
                    status_->setText ( QString::fromUtf8 ( e.what () ) );
                }
            }
        );
    }

private:
    void saveFieldsToDisk ()
    {
        loo_linux::config_sync::Options opts;
        opts.folder = folderEdit_->text ().trimmed ().toStdString ();
        if ( !opts.folder.is_absolute () )
        {
            QSignalBlocker guard ( autoCheck_ );
            autoCheck_->setChecked ( false );
            throw std::runtime_error ( "请先选择已同步目录的绝对路径" );
        }
        opts.automatic = autoCheck_->isChecked ();
        loo_linux::config_sync::save_options ( mappingPath_, opts );
        savedOptions_ = std::move ( opts );
        if ( savedOptions_.automatic )
            autoTimer_.start ();
        else
            autoTimer_.stop ();
    }

    void setControlsBusy ( bool busy )
    {
        running_ = busy;
        for (
            auto* w : QList<QWidget*>{
                providerCombo_,
                folderWidget_,
                autoCheck_,
                syncBtn_,
                saveBtn_,
                useLocalBtn_,
                useRemoteBtn_
            }
        )
        {
            w->setEnabled ( !busy );
        }
    }

    void startSync ( loo_linux::config_sync::Mode mode, bool automatic )
    {
        if ( running_ )
            return;
        if ( busyFn_ && busyFn_ () )
        {
            if ( !automatic )
                status_->setText ( QStringLiteral ( "本地设置正在保存中，请稍后再试。" ) );
            return;
        }
        // Capture only implicitly shared values. File reads, encoding and mount
        // access all happen on the worker, even before the first remote read.
        const auto settings = snapshotFn_ ? snapshotFn_ () : QJsonObject{};
        const auto opts     = savedOptions_;
        const auto mapping  = mappingPath_;
        setControlsBusy ( true );
        status_->setText ( QStringLiteral ( "正在同步…" ) );
        struct Job
        {
            std::vector<unsigned char>         before;
            loo_linux::config_sync::SyncResult result;
            QString                            error;
        };
        auto  job    = std::make_shared<Job> ();
        auto* worker = QThread::create (
            [ job, settings, opts, mapping, mode ]
            {
                try
                {
                    const auto json = QJsonDocument ( QJsonObject{ { "settings", settings } } )
                                          .toJson ( QJsonDocument::Compact )
                                          .toStdString ();
                    job->before     = loo_linux::config_sync::build_local_snapshot ( mapping, json );
                    job->result     = loo_linux::config_sync::synchronize ( mapping, opts, job->before, mode );
                    if ( job->result.status == loo_linux::config_sync::Status::download
                         && job->before != loo_linux::config_sync::build_local_snapshot ( mapping, json ) )
                        throw std::runtime_error ( "同步期间本地设置已更改，请重试。" );
                }
                catch ( const std::exception& e )
                {
                    job->error = QString::fromUtf8 ( e.what () );
                }
            }
        );
        connect ( worker, &QThread::finished, worker, &QObject::deleteLater );
        connect (
            worker,
            &QThread::finished,
            this,
            [ this, job, opts, settings ]
            {
                if ( job->result.status == loo_linux::config_sync::Status::download
                     && ( ( busyFn_ && busyFn_ () ) || ( snapshotFn_ && snapshotFn_ () != settings ) ) )
                    job->error = QStringLiteral ( "本地设置已更改，请重试。" );
                handleSyncFinished ( opts, job->result, job->before, job->error );
            },
            Qt::QueuedConnection
        );
        worker->start ();
    }

    void handleSyncFinished (
        const loo_linux::config_sync::Options&    opts,
        const loo_linux::config_sync::SyncResult& result,
        const std::vector<unsigned char>&         local,
        const QString&                            err
    )
    {
        if ( !err.isEmpty () )
        {
            setControlsBusy ( false );
            status_->setText ( err );
            return;
        }
        using loo_linux::config_sync::Status;
        conflict_ = ( result.status == Status::conflict );
        useLocalBtn_->setVisible ( conflict_ );
        useRemoteBtn_->setVisible ( conflict_ );
        switch ( result.status )
        {
        case Status::unchanged:
            setControlsBusy ( false );
            status_->setText ( QStringLiteral ( "本机与同步目录配置一致。" ) );
            break;
        case Status::uploaded:
            setControlsBusy ( false );
            status_->setText ( QStringLiteral ( "已写入所选目录。" ) );
            break;
        case Status::conflict:
            setControlsBusy ( false );
            status_->setText ( QStringLiteral ( "本机与同步目录版本不同，请选择要保留的版本。" ) );
            break;
        case Status::download:
            if ( onDownload_ )
            {
                onDownload_ (
                    opts,
                    result,
                    local,
                    [ this ] ( bool ok, const QString& msg )
                    {
                        setControlsBusy ( false );
                        status_->setText ( msg );
                        if ( ok )
                        {
                            conflict_ = false;
                            useLocalBtn_->setVisible ( false );
                            useRemoteBtn_->setVisible ( false );
                        }
                    }
                );
            }
            else
            {
                setControlsBusy ( false );
                status_->setText ( QStringLiteral ( "已读取同步目录配置。" ) );
            }
            break;
        }
    }

    std::filesystem::path           mappingPath_;
    bool                            runtime_{};
    SnapshotFn                      snapshotFn_;
    BusyFn                          busyFn_;
    DownloadFn                      onDownload_;
    loo_linux::config_sync::Options savedOptions_;
    QComboBox*                      providerCombo_{};
    QWidget*                        folderWidget_{};
    QLineEdit*                      folderEdit_{};
    QPushButton *                   syncBtn_{}, *saveBtn_{}, *useLocalBtn_{}, *useRemoteBtn_{};
    QCheckBox*                      autoCheck_{};
    QLabel*                         status_{};
    QTimer                          autoTimer_;
    bool                            running_{ false };
    bool                            conflict_{ false };
};

#ifdef LOGI_GUI_TEST
inline bool exerciseFolderSync ()
{
    QTemporaryDir tmp;
    if ( !tmp.isValid () )
        return false;
    const auto mapping = tmp.filePath ( "mappings.ini" );
    QFile      file ( mapping );
    if ( !file.open ( QIODevice::WriteOnly ) || file.write ( "[global]\n0053=MouseBack\n" ) <= 0 )
        return false;
    file.close ();
    const auto root   = tmp.filePath ( "mock" );
    const auto target = root + "/Logi Options Open";
    if ( !QDir ().mkpath ( target ) )
        return false;
    QFile lock ( target + "/.logi-sync-lock.tmp" );
    if ( !lock.open ( QIODevice::ReadWrite ) || ::flock ( lock.handle (), LOCK_EX | LOCK_NB ) )
        return false;

    CloudSyncGroup group (
        mapping.toStdString (),
        true,
        []
        {
            return QJsonObject{};
        },
        []
        {
            return false;
        },
        {},
        nullptr
    );
    auto* folder = group.findChild<QLineEdit*> ( "cloudFolder" );
    auto* sync   = group.findChild<QPushButton*> ( "cloudSyncNow" );
    auto* status = group.findChild<QLabel*> ( "cloudStatus" );
    if ( !folder || !sync || !status || group.findChild<QCheckBox*> ( "cloudAutoSync" )->isChecked () )
        return false;
    folder->setText ( root );
    QElapsedTimer elapsed;
    elapsed.start ();
    sync->click ();
    const auto clickMs = elapsed.elapsed ();
    int        ticks   = 0;
    QTimer     heartbeat;
    QObject::connect (
        &heartbeat,
        &QTimer::timeout,
        &group,
        [ & ]
        {
            ++ticks;
        }
    );
    heartbeat.start ( 10 );
    QTest::qWait ( 200 );
    heartbeat.stop ();
    const bool responsive = clickMs < 500 && ticks > 0 && !sync->isEnabled ();
    lock.close ();
    auto finished = [ & ]
    {
        elapsed.restart ();
        while ( !sync->isEnabled () && elapsed.elapsed () < 5000 )
            QTest::qWait ( 10 );
        return sync->isEnabled ();
    };
    if ( !finished () || !responsive || !QFile::exists ( target + "/settings.logi" ) )
        return false;
    folder->setText ( tmp.filePath ( "disconnected" ) );
    sync->click ();
    if ( !finished () || !status->text ().contains ( "unavailable" ) || QFile::exists ( folder->text () ) )
        return false;
    qInfo () << "folder sync: locked root click_ms" << clickMs << "heartbeat ticks" << ticks << "absent mount rejected";
    return true;
}
#endif

} // namespace loo_ui::linux_panel
