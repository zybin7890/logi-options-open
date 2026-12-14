#pragma once

#include "../flow/flow_lan.hpp"
#include "../linux/ui_prefs.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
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
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <random>

namespace loo_ui::linux_panel {

inline bool sendHudNotification(const QString& title, const QString& body,
                                QSystemTrayIcon* tray = nullptr, bool enabled = true) {
    if (!enabled) return false;
    QDBusInterface dbus(QStringLiteral("org.freedesktop.Notifications"),
                        QStringLiteral("/org/freedesktop/Notifications"),
                        QStringLiteral("org.freedesktop.Notifications"),
                        QDBusConnection::sessionBus());
    if (dbus.isValid()) {
        dbus.asyncCall(QStringLiteral("Notify"),
                       QStringLiteral("Logi Options Open"),
                       static_cast<quint32>(0),
                       QStringLiteral("logi-options-open"),
                       title,
                       body,
                       QStringList{},
                       QVariantMap{},
                       3000);
        return true;
    }
    if (tray && tray->isVisible() && QSystemTrayIcon::supportsMessages()) {
        tray->showMessage(title, body, QSystemTrayIcon::Information, 3000);
        return true;
    }
    if (QGuiApplication::platformName() != QStringLiteral("offscreen")) {
        if (QProcess::startDetached(QStringLiteral("notify-send"),
                                    {QStringLiteral("-a"), QStringLiteral("Logi Options Open"),
                                     QStringLiteral("-t"), QStringLiteral("3000"),
                                     title, body})) {
            return true;
        }
    }
    return false;
}

class PairingPage final : public QWidget {
public:
    using CliRunner = std::function<void(const QString& key, const QStringList& args,
                                         std::function<void(bool, const QString&, const QString&)>)>;
    using HostSwitchHandler = std::function<void(unsigned slot)>;

    explicit PairingPage(CliRunner runner, HostSwitchHandler onHostSwitch, QWidget* parent = nullptr)
        : QWidget(parent), runner_(std::move(runner)), onHostSwitch_(std::move(onHostSwitch)) {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(48, 32, 48, 32);
        layout->setSpacing(14);

        auto* heading = new QLabel(QStringLiteral("Easy-Switch · Bolt 与蓝牙配对"), this);
        heading->setStyleSheet(QStringLiteral("font-size:24px;font-weight:600;"));
        layout->addWidget(heading);

        auto* guidance = new QLabel(
            QStringLiteral("Bolt / Easy-Switch 配对指引：按鼠标底部 Easy-Switch 按钮选择通道 1~3，"
                           "长按 3 秒至 LED 快速闪烁进入配对模式。蓝牙连接请点击「打开蓝牙配对设置」；"
                           "使用 Logi Bolt 接收器配对新设备时可先停止后台，再开启接收器配对锁或使用 Solaar。"),
            this);
        guidance->setWordWrap(true);
        layout->addWidget(guidance);

        auto* hostGroup = new QGroupBox(QStringLiteral("鼠标 Easy-Switch 主机槽位"), this);
        auto* hostLayout = new QHBoxLayout(hostGroup);
        for (unsigned slot = 1; slot <= 3; ++slot) {
            auto* btn = new QPushButton(QStringLiteral("主机 %1").arg(slot), hostGroup);
            btn->setObjectName(QStringLiteral("hostSlot%1").arg(slot));
            connect(btn, &QPushButton::clicked, this, [this, slot] {
                if (onHostSwitch_) onHostSwitch_(slot);
            });
            hostButtons_.push_back(btn);
            hostLayout->addWidget(btn);
        }
        layout->addWidget(hostGroup);

        auto* actions = new QHBoxLayout;
        auto* refreshBtn = new QPushButton(QStringLiteral("刷新接收器与蓝牙状态"), this);
        refreshBtn->setObjectName(QStringLiteral("refreshPairing"));
        auto* btBtn = new QPushButton(QStringLiteral("打开蓝牙配对设置"), this);
        btBtn->setObjectName(QStringLiteral("openBluetoothPair"));
        auto* boltOpenBtn = new QPushButton(QStringLiteral("开启 Bolt 配对锁 (30s)"), this);
        boltOpenBtn->setObjectName(QStringLiteral("openBoltPairLock"));
        actions->addWidget(refreshBtn);
        actions->addWidget(btBtn);
        actions->addWidget(boltOpenBtn);
        actions->addStretch();
        layout->addLayout(actions);

        summary_ = new QListWidget(this);
        summary_->setObjectName(QStringLiteral("pairingList"));
        summary_->setMinimumHeight(180);
        layout->addWidget(summary_, 1);

        status_ = new QLabel(QStringLiteral("点击“刷新接收器与蓝牙状态”读取 Bolt 槽位与本机蓝牙设备。"), this);
        status_->setObjectName(QStringLiteral("pairingStatus"));
        status_->setWordWrap(true);
        layout->addWidget(status_);

        connect(refreshBtn, &QPushButton::clicked, this, [this] { refresh(); });
        connect(btBtn, &QPushButton::clicked, this, [this] {
            if (!runner_) return;
            runner_(QStringLiteral("bluetooth-pair"), {QStringLiteral("bluetooth-pair")},
                    [this](bool ok, const QString& out, const QString& err) {
                        status_->setText(ok ? QStringLiteral("已打开系统蓝牙配对界面：") + out
                                            : (err.isEmpty() ? QStringLiteral("无法启动系统蓝牙设置。") : err));
                    });
        });
        connect(boltOpenBtn, &QPushButton::clicked, this, [this] {
            if (!runner_) return;
            runner_(QStringLiteral("bolt-pair-open"), {QStringLiteral("bolt-pair-open"), QStringLiteral("30")},
                    [this](bool ok, const QString&, const QString& err) {
                        status_->setText(ok ? QStringLiteral("Bolt 接收器配对锁已开启 30 秒，请长按鼠标 Easy-Switch 按钮。")
                                            : (err.isEmpty() ? QStringLiteral("开启 Bolt 配对锁失败。") : err));
                    });
        });
    }

    void refresh() {
        if (!runner_) return;
        runner_(QStringLiteral("pairing-status"), {QStringLiteral("pairing-status")},
                [this](bool ok, const QString& out, const QString& err) {
                    if (!ok) {
                        status_->setText(err.isEmpty() ? QStringLiteral("读取配对状态失败。") : err);
                        return;
                    }
                    const auto doc = QJsonDocument::fromJson(out.toUtf8());
                    if (!doc.isObject()) {
                        status_->setText(QStringLiteral("配对状态 JSON 解析失败。"));
                        return;
                    }
                    applySnapshot(doc.object());
                });
    }

    void applySnapshot(const QJsonObject& obj) {
        summary_->clear();
        const auto hosts = obj.value(QStringLiteral("host_slots")).toArray();
        for (int i = 0; i < 3; ++i) {
            auto* btn = hostButtons_[i];
            btn->setText(QStringLiteral("主机 %1").arg(i + 1));
        }
        for (const auto& val : hosts) {
            const auto h = val.toObject();
            const int slot = h.value(QStringLiteral("slot")).toInt();
            const bool current = h.value(QStringLiteral("current")).toBool();
            const auto pairedVal = h.value(QStringLiteral("paired"));
            const QString state = current ? QStringLiteral("当前")
                : (pairedVal.isBool() ? (pairedVal.toBool() ? QStringLiteral("已配对") : QStringLiteral("空闲"))
                                      : QStringLiteral("未知"));
            if (slot >= 1 && slot <= 3)
                hostButtons_[slot - 1]->setText(QStringLiteral("主机 %1 (%2)").arg(slot).arg(state));
            summary_->addItem(QStringLiteral("[Easy-Switch 槽位 %1] %2").arg(slot).arg(state));
        }
        const auto receivers = obj.value(QStringLiteral("receivers")).toArray();
        for (const auto& val : receivers) {
            const auto r = val.toObject();
            summary_->addItem(QStringLiteral("[接收器] %1 (%2) FW %3")
                                  .arg(r.value(QStringLiteral("kind")).toString(),
                                       r.value(QStringLiteral("product")).toString(),
                                       r.value(QStringLiteral("firmware")).toString(QStringLiteral("-"))));
            for (const auto& sv : r.value(QStringLiteral("slots")).toArray()) {
                const auto s = sv.toObject();
                summary_->addItem(QStringLiteral("  └ 槽位 %1: %2 (SN %3)")
                                      .arg(s.value(QStringLiteral("slot")).toInt())
                                      .arg(s.value(QStringLiteral("name")).toString(),
                                           s.value(QStringLiteral("serial")).toString(QStringLiteral("-"))));
            }
        }
        const auto bt = obj.value(QStringLiteral("bluetooth")).toArray();
        for (const auto& bv : bt) {
            const auto b = bv.toObject();
            summary_->addItem(QStringLiteral("[蓝牙] %1 (%2) · %3%4")
                                  .arg(b.value(QStringLiteral("name")).toString(),
                                       b.value(QStringLiteral("address")).toString(),
                                       b.value(QStringLiteral("connected")).toBool() ? QStringLiteral("已连接") : QStringLiteral("未连接"),
                                       b.value(QStringLiteral("paired")).toBool() ? QStringLiteral(" · 已配对") : QString{}));
        }
        if (summary_->count() == 0)
            summary_->addItem(QStringLiteral("未检测到 Bolt 接收器或蓝牙设备。"));
        const auto note = obj.value(QStringLiteral("note")).toString();
        status_->setText(note.isEmpty() ? QStringLiteral("已更新 Bolt 接收器与蓝牙状态。") : note);
    }

private:
    CliRunner runner_;
    HostSwitchHandler onHostSwitch_;
    QList<QPushButton*> hostButtons_;
    QListWidget* summary_{};
    QLabel* status_{};
};

class FlowPage final : public QWidget {
public:
    using NotifyHandler = std::function<void(const QString&, const QString&)>;
    using SavePrefsHandler = std::function<void(const loo_linux::UiPrefs&)>;

    explicit FlowPage(loo_linux::UiPrefs prefs, NotifyHandler onNotify,
                      SavePrefsHandler onSavePrefs, QWidget* parent = nullptr)
        : QWidget(parent), prefs_(std::move(prefs)),
          onNotify_(std::move(onNotify)), onSavePrefs_(std::move(onSavePrefs)) {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(48, 28, 48, 28);
        layout->setSpacing(12);

        auto* title = new QLabel(QStringLiteral("Flow · 局域网发现与剪贴板同步"), this);
        title->setStyleSheet(QStringLiteral("font-size:24px;font-weight:600;"));
        layout->addWidget(title);

        auto* info = new QLabel(
            QStringLiteral("使用与 Windows 原生版兼容的 Flow 协议（UDP 59836 局域网发现 + TCP HMAC-SHA256 校验帧）。"
                           "两端配置相同 PIN 后即可自动发现、Ping 连通性并同步 UTF-8 剪贴板。"),
            this);
        info->setWordWrap(true);
        layout->addWidget(info);

        auto* form = new QFormLayout;
        form->setVerticalSpacing(10);

        pinEdit_ = new QLineEdit(QString::fromStdString(prefs_.flow_pin), this);
        pinEdit_->setObjectName(QStringLiteral("flowPin"));
        pinEdit_->setPlaceholderText(QStringLiteral("输入或生成共享 PIN（例如 LOGI2026）"));
        pinEdit_->setEchoMode(QLineEdit::Password);

        auto* pinRow = new QHBoxLayout;
        auto* genPin = new QPushButton(QStringLiteral("生成随机 PIN"), this);
        genPin->setObjectName(QStringLiteral("generateFlowPin"));
        auto* showPin = new QPushButton(QStringLiteral("显示/隐藏"), this);
        showPin->setObjectName(QStringLiteral("toggleFlowPinVisibility"));
        pinRow->addWidget(pinEdit_, 1);
        pinRow->addWidget(genPin);
        pinRow->addWidget(showPin);
        form->addRow(QStringLiteral("共享 PIN"), pinRow);

        auto* portRow = new QHBoxLayout;
        localPort_ = new QSpinBox(this);
        localPort_->setRange(1024, 65535);
        localPort_->setValue(static_cast<int>(prefs_.flow_port));
        udpPort_ = new QSpinBox(this);
        udpPort_->setRange(1024, 65535);
        udpPort_->setValue(static_cast<int>(prefs_.flow_udp_port));
        portRow->addWidget(new QLabel(QStringLiteral("TCP:"), this));
        portRow->addWidget(localPort_);
        portRow->addWidget(new QLabel(QStringLiteral("UDP 发现:"), this));
        portRow->addWidget(udpPort_);
        form->addRow(QStringLiteral("本机监听端口"), portRow);

        auto* peerRow = new QHBoxLayout;
        peerHost_ = new QLineEdit(QString::fromStdString(prefs_.flow_peer_host), this);
        peerHost_->setObjectName(QStringLiteral("flowPeerHost"));
        peerHost_->setPlaceholderText(QStringLiteral("对端 IP，例如 192.168.1.20 或 127.0.0.1"));
        peerPort_ = new QSpinBox(this);
        peerPort_->setRange(1, 65535);
        peerPort_->setValue(static_cast<int>(prefs_.flow_peer_port));
        peerEdge_ = new QComboBox(this);
        peerEdge_->addItems({QStringLiteral("right"), QStringLiteral("left"),
                             QStringLiteral("top"), QStringLiteral("bottom")});
        peerEdge_->setCurrentText(QString::fromStdString(prefs_.flow_peer_edge));
        peerRow->addWidget(peerHost_, 1);
        peerRow->addWidget(peerPort_);
        peerRow->addWidget(peerEdge_);
        form->addRow(QStringLiteral("目标对端"), peerRow);

        shareClipCheck_ = new QCheckBox(QStringLiteral("复制文本时自动同步剪贴板到对端"), this);
        shareClipCheck_->setObjectName(QStringLiteral("flowShareClipboard"));
        shareClipCheck_->setChecked(prefs_.flow_share_clipboard);
        form->addRow(shareClipCheck_);
        layout->addLayout(form);

        auto* controls = new QHBoxLayout;
        toggleBtn_ = new QPushButton(QStringLiteral("开启 Flow 服务"), this);
        toggleBtn_->setObjectName(QStringLiteral("toggleFlowService"));
        discoverBtn_ = new QPushButton(QStringLiteral("广播发现"), this);
        discoverBtn_->setObjectName(QStringLiteral("discoverFlowPeers"));
        pingBtn_ = new QPushButton(QStringLiteral("Ping 对端"), this);
        pingBtn_->setObjectName(QStringLiteral("pingFlowPeer"));
        syncClipBtn_ = new QPushButton(QStringLiteral("立即发送剪贴板"), this);
        syncClipBtn_->setObjectName(QStringLiteral("sendFlowClipboard"));
        controls->addWidget(toggleBtn_);
        controls->addWidget(discoverBtn_);
        controls->addWidget(pingBtn_);
        controls->addWidget(syncClipBtn_);
        controls->addStretch();
        layout->addLayout(controls);

        peersList_ = new QListWidget(this);
        peersList_->setObjectName(QStringLiteral("flowPeersList"));
        peersList_->setMinimumHeight(110);
        layout->addWidget(peersList_, 1);

        status_ = new QLabel(QStringLiteral("Flow 服务未启动"), this);
        status_->setObjectName(QStringLiteral("flowStatus"));
        status_->setWordWrap(true);
        layout->addWidget(status_);

        connect(genPin, &QPushButton::clicked, this, [this] {
            static constexpr char chars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
            std::random_device rd;
            QString pin;
            for (int i = 0; i < 12; ++i) pin.append(QLatin1Char(chars[rd() % (sizeof(chars) - 1)]));
            pinEdit_->setText(pin);
            saveCurrentPrefs();
        });
        connect(showPin, &QPushButton::clicked, this, [this] {
            pinEdit_->setEchoMode(pinEdit_->echoMode() == QLineEdit::Password ? QLineEdit::Normal : QLineEdit::Password);
        });
        connect(toggleBtn_, &QPushButton::clicked, this, [this] {
            if (controller_.running()) stopService();
            else startService();
        });
        connect(discoverBtn_, &QPushButton::clicked, this, [this] {
            if (!controller_.running()) {
                status_->setText(QStringLiteral("请先开启 Flow 服务。"));
                return;
            }
            controller_.broadcast_presence(static_cast<unsigned>(udpPort_->value()));
            status_->setText(QStringLiteral("已发送局域网发现广播（UDP %1）。").arg(udpPort_->value()));
        });
        connect(pingBtn_, &QPushButton::clicked, this, [this] {
            const auto host = peerHost_->text().trimmed().toStdString();
            const unsigned port = static_cast<unsigned>(peerPort_->value());
            const auto pin = pinEdit_->text().trimmed().toStdString();
            if (host.empty() || pin.empty()) {
                status_->setText(QStringLiteral("请输入对端 IP 与共享 PIN。"));
                return;
            }
            const bool ok = controller_.ping_peer(host, port, pin, 800);
            status_->setText(ok ? QStringLiteral("Ping %1:%2 成功（HMAC 校验通过）。")
                                      .arg(QString::fromStdString(host)).arg(port)
                                : QStringLiteral("Ping %1:%2 失败或 PIN 不匹配。")
                                      .arg(QString::fromStdString(host)).arg(port));
        });
        connect(syncClipBtn_, &QPushButton::clicked, this, [this] {
            sendClipboardText(QApplication::clipboard()->text());
        });
        connect(peersList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
            const auto parts = item->data(Qt::UserRole).toStringList();
            if (parts.size() == 2) {
                peerHost_->setText(parts[0]);
                peerPort_->setValue(parts[1].toInt());
            }
        });
        connect(shareClipCheck_, &QCheckBox::toggled, this, [this] { saveCurrentPrefs(); });
        connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this] {
            if (!controller_.running() || !shareClipCheck_->isChecked()) return;
            const auto* mime = QApplication::clipboard()->mimeData();
            if (!mime || !mime->hasText() || mime->hasUrls()) return;
            const auto text = mime->text();
            if (text.isEmpty() || text == lastClipboard_) return;
            sendClipboardText(text);
        });

        discoveryTimer_.setInterval(5000);
        connect(&discoveryTimer_, &QTimer::timeout, this, [this] {
            if (controller_.running())
                controller_.broadcast_presence(static_cast<unsigned>(udpPort_->value()));
        });
    }

    ~FlowPage() override { controller_.stop(); }

    void updatePrefs(const loo_linux::UiPrefs& prefs) {
        prefs_ = prefs;
        pinEdit_->setText(QString::fromStdString(prefs_.flow_pin));
        localPort_->setValue(static_cast<int>(prefs_.flow_port));
        udpPort_->setValue(static_cast<int>(prefs_.flow_udp_port));
        peerHost_->setText(QString::fromStdString(prefs_.flow_peer_host));
        peerPort_->setValue(static_cast<int>(prefs_.flow_peer_port));
        peerEdge_->setCurrentText(QString::fromStdString(prefs_.flow_peer_edge));
        shareClipCheck_->setChecked(prefs_.flow_share_clipboard);
    }

private:
    void saveCurrentPrefs() {
        prefs_.flow_enabled = controller_.running();
        prefs_.flow_pin = pinEdit_->text().trimmed().toStdString();
        prefs_.flow_port = static_cast<unsigned>(localPort_->value());
        prefs_.flow_udp_port = static_cast<unsigned>(udpPort_->value());
        prefs_.flow_peer_host = peerHost_->text().trimmed().toStdString();
        prefs_.flow_peer_port = static_cast<unsigned>(peerPort_->value());
        prefs_.flow_peer_edge = peerEdge_->currentText().toStdString();
        prefs_.flow_share_clipboard = shareClipCheck_->isChecked();
        if (onSavePrefs_) onSavePrefs_(prefs_);
    }

    bool startService() {
        const auto pin = pinEdit_->text().trimmed().toStdString();
        if (pin.empty()) {
            status_->setText(QStringLiteral("请先输入或生成共享 PIN。"));
            return false;
        }
        loo_flow::Controller::Callbacks cb;
        cb.on_clipboard = [this](const std::string& utf8) {
            const auto qtext = QString::fromUtf8(utf8.data(), static_cast<int>(utf8.size()));
            QMetaObject::invokeMethod(this, [this, qtext] {
                lastClipboard_ = qtext;
                QApplication::clipboard()->setText(qtext);
                status_->setText(QStringLiteral("已接收来自 Flow 对端的剪贴板文本（%1 字符）。").arg(qtext.size()));
            }, Qt::QueuedConnection);
        };
        cb.on_edge_enter = [this](const loo_flow::EdgeEvent& ev) {
            const auto qtext = QString::fromUtf8(ev.clipboard_utf8.data(), static_cast<int>(ev.clipboard_utf8.size()));
            const auto peerName = QString::fromUtf8(ev.peer_name.data(), static_cast<int>(ev.peer_name.size()));
            QMetaObject::invokeMethod(this, [this, qtext, peerName] {
                if (!qtext.isEmpty()) {
                    lastClipboard_ = qtext;
                    QApplication::clipboard()->setText(qtext);
                }
                status_->setText(QStringLiteral("Flow 切换接入：来自 %1").arg(peerName));
                if (onNotify_) onNotify_(QStringLiteral("Flow 跨机接入"), QStringLiteral("来自 %1").arg(peerName));
            }, Qt::QueuedConnection);
        };
        cb.on_discovered = [this](const loo_flow::DiscoveredPeer&) {
            QMetaObject::invokeMethod(this, [this] { refreshDiscoveredList(); }, Qt::QueuedConnection);
        };

        const auto hostName = loo_flow::local_computer_name_utf8();
        const bool ok = controller_.start(
            static_cast<unsigned>(localPort_->value()), pin, hostName, hostName,
            1920, 1080, std::move(cb), true, static_cast<unsigned>(udpPort_->value()));
        if (!ok) {
            status_->setText(QStringLiteral("启动 Flow 服务失败，请检查端口 %1 / %2 是否被占用。")
                                 .arg(localPort_->value()).arg(udpPort_->value()));
            return false;
        }
        toggleBtn_->setText(QStringLiteral("停止 Flow 服务"));
        pinEdit_->setEnabled(false);
        localPort_->setEnabled(false);
        udpPort_->setEnabled(false);
        discoveryTimer_.start();
        controller_.broadcast_presence(static_cast<unsigned>(udpPort_->value()));
        status_->setText(QStringLiteral("Flow 服务已启动（TCP %1 · UDP %2）")
                             .arg(controller_.bound_port()).arg(controller_.bound_udp_port()));
        saveCurrentPrefs();
        return true;
    }

    void stopService() {
        discoveryTimer_.stop();
        controller_.stop();
        toggleBtn_->setText(QStringLiteral("开启 Flow 服务"));
        pinEdit_->setEnabled(true);
        localPort_->setEnabled(true);
        udpPort_->setEnabled(true);
        status_->setText(QStringLiteral("Flow 服务已停止"));
        saveCurrentPrefs();
    }

    void refreshDiscoveredList() {
        peersList_->clear();
        for (const auto& peer : controller_.discovered_peers()) {
            const auto label = QStringLiteral("%1 (%2:%3 · %4x%5)")
                .arg(QString::fromUtf8(peer.name.data(), static_cast<int>(peer.name.size())),
                     QString::fromUtf8(peer.host.data(), static_cast<int>(peer.host.size())))
                .arg(peer.port).arg(peer.screen_width).arg(peer.screen_height);
            auto* item = new QListWidgetItem(label, peersList_);
            item->setData(Qt::UserRole, QStringList{
                QString::fromUtf8(peer.host.data(), static_cast<int>(peer.host.size())),
                QString::number(peer.port)});
            if (peerHost_->text().trimmed().isEmpty()) {
                peerHost_->setText(QString::fromUtf8(peer.host.data(), static_cast<int>(peer.host.size())));
                peerPort_->setValue(static_cast<int>(peer.port));
            }
        }
    }

    void sendClipboardText(const QString& text) {
        if (text.isEmpty()) return;
        const auto pin = pinEdit_->text().trimmed().toStdString();
        auto host = peerHost_->text().trimmed().toStdString();
        unsigned port = static_cast<unsigned>(peerPort_->value());
        if (host.empty()) {
            const auto peers = controller_.discovered_peers();
            if (!peers.empty()) {
                host = peers.front().host;
                port = peers.front().port;
            }
        }
        if (host.empty() || pin.empty()) return;
        loo_flow::PeerConfig peer;
        peer.host = host;
        peer.port = port;
        peer.edge = loo_flow::parse_edge(peerEdge_->currentText().toStdString());
        peer.host_slot = prefs_.flow_peer_slot;
        lastClipboard_ = text;
        const auto utf8 = text.toUtf8();
        const bool ok = controller_.send_clipboard(
            peer, std::string_view(utf8.constData(), static_cast<std::size_t>(utf8.size())), pin, 800);
        status_->setText(ok ? QStringLiteral("已向 %1:%2 同步剪贴板（%3 字符）。")
                                  .arg(QString::fromStdString(host)).arg(port).arg(text.size())
                            : QStringLiteral("向 %1:%2 同步剪贴板失败。")
                                  .arg(QString::fromStdString(host)).arg(port));
    }

    loo_linux::UiPrefs prefs_;
    NotifyHandler onNotify_;
    SavePrefsHandler onSavePrefs_;
    loo_flow::Controller controller_;
    QLineEdit *pinEdit_{}, *peerHost_{};
    QSpinBox *localPort_{}, *udpPort_{}, *peerPort_{};
    QComboBox* peerEdge_{};
    QCheckBox* shareClipCheck_{};
    QPushButton *toggleBtn_{}, *discoverBtn_{}, *pingBtn_{}, *syncClipBtn_{};
    QListWidget* peersList_{};
    QLabel* status_{};
    QTimer discoveryTimer_;
    QString lastClipboard_;
};

} // namespace loo_ui::linux_panel
