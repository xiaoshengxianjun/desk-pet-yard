#include "yard.h"
#include "pettype.h"
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QScreen>
#include <QVBoxLayout>
#include <algorithm>

namespace {
qint64 nowSeconds() { return QDateTime::currentSecsSinceEpoch(); }
constexpr auto reminderKey = "reminder";
} // namespace

Yard::Yard(Store &store, bool testing) : Yard(store, store.read("pet"), testing) {}

Yard::Yard(Store &store, const QJsonObject &prefs, bool testing)
    : m_store(store), m_pet(prefs["species"].toString(), prefs["scalePercent"].toInt(defaultPetScale)),
      m_bubble(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
      m_testing(testing) {
    m_name = prefs["name"].toString();
    m_pet.setTitle(QStringLiteral("桌角小院 · %1").arg(m_name));
    m_quiet = prefs["quiet"].toBool();
    m_lastMeal = prefs["meal"].toInteger();
    m_pet.restoreHome(prefs["home"].toObject());
    m_pet.setQuiet(m_quiet);
    m_bubble.setWindowTitle(QStringLiteral("桌角小院 · 提醒"));
    m_bubble.setAttribute(Qt::WA_ShowWithoutActivating);
    m_bubble.setStyleSheet("QDialog{background:#fbf7ef;color:#342d24;border:1px solid #b8aa91;} "
                           "QLabel{color:#342d24;background:transparent;font-size:14px;} "
                           "QPushButton{padding:4px 9px;min-height:22px;}");
    auto *layout = new QVBoxLayout(&m_bubble);
    layout->setContentsMargins(12, 9, 12, 9);
    m_message = new QLabel(&m_bubble);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setWordWrap(true);
    m_message->setFixedWidth(186);
    layout->addWidget(m_message);
    auto *buttons = new QHBoxLayout;
    m_done = new QPushButton(QStringLiteral("完成"));
    m_later = new QPushButton(QStringLiteral("10 分钟后"));
    buttons->addWidget(m_done);
    buttons->addWidget(m_later);
    layout->addLayout(buttons);
    connect(m_done, &QPushButton::clicked, this, [this] { completeReminder(false); });
    connect(m_later, &QPushButton::clicked, this, [this] { completeReminder(true); });
    m_bubbleTimer.setSingleShot(true);
    connect(&m_bubbleTimer, &QTimer::timeout, &m_bubble, &QWidget::hide);
    buildMenu();
    connect(&m_pet, &PetWindow::feedRequested, this, &Yard::feed);
    connect(&m_pet, &PetWindow::homeChanged, this, &Yard::savePrefs);
    connect(&m_pet, &PetWindow::menuRequested, this, &Yard::openPetMenu);
    connect(&m_visit, &Visit::failed, this, [this](const QString &text) {
        if (!m_testing)
            QMessageBox::information(nullptr, QStringLiteral("宠物串门"), text);
    });
    connect(&m_visit, &Visit::arrived, this, [this](bool outgoing, const QString &species) {
        m_tripEnd->setEnabled(true);
        if (outgoing) {
            m_away = true;
            m_bubble.hide();
            m_pet.hidePet();
        } else {
            m_guest = std::make_unique<PetWindow>(species, m_pet.scalePercent(), true);
            positionGuest();
            m_guest->showPet();
            m_guest->play("walk");
            connect(m_guest.get(), &PetWindow::feedRequested, this, [this] {
                if (m_guest)
                    m_guest->play("eat");
            });
            m_guestPopup = std::make_unique<PetMenu>(*m_guest, *m_tripEnd);
            showBubble(QStringLiteral("邻居家的%1来串门了。").arg(petType(species).label));
        }
    });
    connect(&m_visit, &Visit::ended, this, [this] {
        // Disconnecting may happen from an input event on the guest window.
        if (m_guest) {
            m_guestPopup->close();
            m_guestPopup.release()->deleteLater();
            m_guest->hidePet();
            m_guest.release()->deleteLater();
        }
        m_tripEnd->setEnabled(false);
        if (m_away && !m_hidden && !suspended())
            m_pet.showPet();
        m_away = false;
    });
    m_tray.setIcon(QIcon(petType(m_pet.species()).assetBase() + "-portrait.png"));
    m_tray.setToolTip(QStringLiteral("桌角小院 · %1\n点击宠物投喂，右键打开菜单").arg(m_name));
    m_tray.setContextMenu(&m_menu);
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger && m_hidden)
            setHidden(false);
    });
    connect(&m_tray, &QSystemTrayIcon::messageClicked, this, [this] {
        setHidden(false);
        if (m_pending)
            showBubble(m_store.read(reminderKey)["text"].toString(), true);
    });
    if (!m_testing && QSystemTrayIcon::isSystemTrayAvailable())
        m_tray.show();
    m_pet.showPet();
    m_clock.setSingleShot(true);
    connect(&m_clock, &QTimer::timeout, this, &Yard::checkReminder);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this] { checkReminder(); });
    checkReminder();
    if (!prefs.contains("introduced") && !m_testing && !m_pending) {
        showBubble(QStringLiteral("我是%1。点我可以投喂，右键可以设置提醒。").arg(m_name));
        savePrefs();
    }
}
Yard::~Yard() {
    m_clock.stop();
    m_bubbleTimer.stop();
    m_pet.hidePet();
    m_visit.disconnect(this);
    m_visit.finish();
    m_popup->close();
    m_menu.close();
    m_tray.hide();
}

void Yard::positionGuest() {
    auto *screen = m_pet.screen();
    if (!screen)
        return;
    const QRect area = screen->availableGeometry();
    const int spaceLeft = m_pet.x() - area.x();
    const int spaceRight = area.right() + 1 - m_pet.x() - m_pet.width();
    const int guestX = spaceLeft >= m_guest->width() || spaceLeft >= spaceRight
                           ? m_pet.x() - m_guest->width() : m_pet.x() + m_pet.width();
    m_guest->restoreHome({{"screen", screen->name()},
                          {"dx", area.right() + 1 - guestX - m_guest->width()},
                          {"dy", area.bottom() + 1 - m_pet.y() - m_pet.height()}});
}

void Yard::savePrefs() {
    auto pet = m_store.read("pet");
    pet["name"] = m_name;
    pet["species"] = m_pet.species();
    pet["coat"] = petType(m_pet.species()).coat;
    pet["scalePercent"] = m_pet.scalePercent();
    pet["quiet"] = m_quiet;
    pet["meal"] = m_lastMeal;
    pet["home"] = m_pet.home();
    pet["introduced"] = true;
    m_store.write("pet", pet);
}

void Yard::buildMenu() {
    m_menu.setTitle(QStringLiteral("桌角小院"));
    m_menu.addSection(QStringLiteral("%1 · 桌角小院").arg(QString(m_name).replace('&', "&&")));
    m_feed = m_menu.addAction(QStringLiteral("喂%1").arg(petType(m_pet.species()).food), this, &Yard::feed);
    auto *motions = new QActionGroup(&m_menu);
    auto addMotion = [&](const QString &label, const QString &clip) {
        auto *action = m_menu.addAction(label, this, [this, clip] {
            if (m_away || suspended() || m_pending)
                return;
            setHidden(false);
            m_bubble.hide();
            m_pet.play(clip);
        });
        action->setObjectName(clip);
        motions->addAction(action);
    };
    addMotion(QStringLiteral("散散步"), "walk");
    addMotion(QStringLiteral("跑一跑"), "run");
    addMotion(QStringLiteral("发疯（%1 秒）").arg(PetWindow::frenzyDurationSeconds), "frenzy");
    m_menu.addSeparator();
    auto *pets = m_menu.addMenu(QStringLiteral("切换宠物"));
    auto *petGroup = new QActionGroup(pets);
    for (const auto &type : petTypes()) {
        auto *action = pets->addAction(type.label);
        action->setObjectName("pet-" + type.species);
        petGroup->addAction(action);
        action->setCheckable(true);
        action->setChecked(m_pet.species() == type.species);
        connect(action, &QAction::triggered, this, [this, type] {
            if (type.species == m_pet.species())
                return;
            m_visit.finish();
            m_pet.setAppearance(type.species, m_pet.scalePercent());
            m_feed->setText(QStringLiteral("喂%1").arg(type.food));
            m_tray.setIcon(QIcon(type.assetBase() + "-portrait.png"));
            savePrefs();
        });
    }
    auto *sizes = m_menu.addMenu(QStringLiteral("宠物大小"));
    auto *sizeGroup = new QActionGroup(sizes);
    for (int scale : petScales) {
        const auto label = scale == defaultPetScale ? QStringLiteral("%1%（默认）") : QStringLiteral("%1%");
        auto *action = sizes->addAction(label.arg(scale));
        action->setObjectName("scale-" + QString::number(scale));
        action->setCheckable(true);
        sizeGroup->addAction(action);
        action->setChecked(m_pet.scalePercent() == scale);
        connect(action, &QAction::triggered, this, [this, scale] {
            m_pet.setAppearance(m_pet.species(), scale);
            if (m_guest) {
                m_guest->setAppearance(m_guest->species(), scale);
                positionGuest();
            }
            if (m_bubble.isVisible())
                showBubble(m_message->text(), m_done->isVisible());
            savePrefs();
        });
    }
    auto *reminders = m_menu.addMenu(QStringLiteral("提醒"));
    reminders->addAction(QStringLiteral("定时提醒…"), this, &Yard::editReminder)->setObjectName("editReminder");
    reminders->addAction(QStringLiteral("查看待处理提醒"), this, [this] {
        if (m_away)
            m_visit.finish();
        setHidden(false);
        if (m_pending)
            showBubble(m_store.read(reminderKey)["text"].toString(), true);
        else
            showBubble(QStringLiteral("暂时没有到期提醒。"));
    });
    auto *visits = m_menu.addMenu(QStringLiteral("宠物串门"));
    visits->addAction(QStringLiteral("邀请好友的宠物…"), this, &Yard::invite);
    visits->addAction(QStringLiteral("用邀请去做客…"), this, &Yard::travel);
    m_tripEnd = visits->addAction(QStringLiteral("提前结束拜访"), this, [this] { m_visit.finish(); });
    m_tripEnd->setEnabled(false);
    m_menu.addSeparator();
    m_quietItem = m_menu.addAction(QStringLiteral("安静模式"));
    m_quietItem->setObjectName("quiet");
    m_quietItem->setCheckable(true);
    m_quietItem->setChecked(m_quiet);
    connect(m_quietItem, &QAction::toggled, this, &Yard::setQuiet);
    auto *location = m_menu.addMenu(QStringLiteral("桌面位置"));
    m_show = location->addAction(QStringLiteral("收起宠物"));
    connect(m_show, &QAction::triggered, this, [this] { setHidden(!m_hidden); });
    location->addAction(QStringLiteral("回到右下角"), this, [this] {
        m_visit.finish();
        m_pet.restoreHome({});
        setHidden(false);
        if (!suspended())
            m_pet.showPet();
        savePrefs();
    });
    m_menu.addSeparator();
    auto *quit = m_menu.addAction(QStringLiteral("退出桌角小院"), qApp, &QCoreApplication::quit);
    quit->setObjectName("quitYard");
    quit->setMenuRole(QAction::QuitRole);
    quit->setShortcut(QKeySequence::Quit);
    m_popup = std::make_unique<PetMenu>(m_menu);
    auto refresh = [this, motions] { motions->setEnabled(!m_away && !suspended() && !m_pending); };
    connect(&m_menu, &QMenu::aboutToShow, this, refresh);
    connect(m_popup.get(), &QMenu::aboutToShow, this, refresh);
}

void Yard::openPetMenu(QPoint position) {
    m_popup->openAt(position, m_name, m_pet.species(), m_pet.scalePercent());
}

void Yard::setHidden(bool hidden) {
    if (hidden && !QSystemTrayIcon::isSystemTrayAvailable()) {
        showBubble(QStringLiteral("系统托盘不可用，宠物会留在桌面。"));
        return;
    }
    if (hidden == m_hidden)
        return;
    m_hidden = hidden;
    if (hidden) {
        m_visit.finish();
        m_bubble.hide();
        m_pet.hidePet();
    } else if (!m_away && !suspended())
        m_pet.showPet();
    m_show->setText(hidden ? QStringLiteral("显示宠物") : QStringLiteral("收起宠物"));
    if (!hidden && m_pending && !m_quiet)
        showBubble(m_store.read(reminderKey)["text"].toString(), true);
}

void Yard::setQuiet(bool quiet) {
    m_quiet = quiet;
    m_pet.setQuiet(quiet);
    if (quiet) {
        m_visit.finish();
        m_bubble.hide();
    } else if (m_pending && !m_hidden)
        showBubble(m_store.read(reminderKey)["text"].toString(), true);
    savePrefs();
}

void Yard::setSuspended(bool pause, PauseSource source) {
    const bool wasSuspended = suspended();
    m_pauses.setFlag(source, pause);
    if (suspended() == wasSuspended)
        return;
    if (suspended()) {
        m_popup->close();
        m_visit.finish();
        m_bubble.hide();
        m_pet.hidePet();
        m_clock.stop();
    } else {
        if (!m_hidden)
            m_pet.showPet();
        if (m_pending && !m_hidden && !m_quiet)
            showBubble(m_store.read(reminderKey)["text"].toString(), true);
        checkReminder();
    }
}

void Yard::showBubble(const QString &message, bool buttons) {
    if (m_testing || suspended() || (m_pending && !buttons))
        return;
    m_bubbleTimer.stop();
    m_message->setText(message);
    m_done->setVisible(buttons);
    m_later->setVisible(buttons);
    m_bubble.adjustSize();
    auto *screen = m_pet.screen();
    if (!screen)
        return;
    const QRect a = screen->availableGeometry();
    const int x = std::clamp(m_pet.x() + m_pet.width() / 2 - m_bubble.width() / 2, a.left(),
                             std::max(a.left(), a.right() - m_bubble.width() + 1));
    const int y = std::clamp(m_pet.y() - m_bubble.height() + 15, a.top(),
                             std::max(a.top(), a.bottom() - m_bubble.height() + 1));
    m_bubble.move(x, y);
    m_bubble.show();
    if (!buttons)
        m_bubbleTimer.start(4200);
}

void Yard::feed() {
    if (m_away || suspended())
        return;
    setHidden(false);
    if (nowSeconds() - m_lastMeal < 12) {
        showBubble(QStringLiteral("%1还在嚼上一口%2。").arg(m_name, petType(m_pet.species()).food));
        return;
    }
    m_lastMeal = nowSeconds();
    savePrefs();
    m_pet.play("eat");
    showBubble(QStringLiteral("%1低下头，嚼起了%2。").arg(m_name, petType(m_pet.species()).food));
}

void Yard::editReminder() {
    const auto existing = m_store.read(reminderKey);
    QDialog dialog;
    dialog.setWindowTitle(QStringLiteral("桌角小院 · 定时提醒"));
    auto *form = new QFormLayout(&dialog);
    QLineEdit text(existing["text"].toString(QStringLiteral("起来走走")), &dialog);
    text.setMaxLength(80);
    QDateTimeEdit when(QDateTime::currentDateTime().addSecs(300), &dialog);
    const auto old = QDateTime::fromSecsSinceEpoch(existing["next"].toInteger());
    if (old > QDateTime::currentDateTime())
        when.setDateTime(old);
    when.setDisplayFormat("yyyy-MM-dd HH:mm");
    when.setCalendarPopup(true);
    QComboBox repeat;
    repeat.addItems(
        {QStringLiteral("仅一次"), QStringLiteral("每天"), QStringLiteral("工作日（周一至周五）")});
    repeat.setCurrentIndex(existing["repeat"].toInt());
    form->addRow(QStringLiteral("提醒内容"), &text);
    form->addRow(QStringLiteral("下次时间"), &when);
    form->addRow(QStringLiteral("重复"), &repeat);
    QLabel hint;
    hint.setWordWrap(true);
    hint.setText(QStringLiteral("同时保留一个提醒计划。电脑休眠期间错过的提醒会在恢复后出现。"));
    form->addRow(&hint);
    QDialogButtonBox buttons;
    auto *save = buttons.addButton(QStringLiteral("保存"), QDialogButtonBox::AcceptRole);
    buttons.addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    if (!existing.isEmpty()) {
        auto *clear = buttons.addButton(QStringLiteral("删除提醒"), QDialogButtonBox::DestructiveRole);
        connect(clear, &QPushButton::clicked, &dialog, [&] {
            if (m_store.write(reminderKey, {}))
                dialog.accept();
            else
                hint.setText(QStringLiteral("删除失败，请检查磁盘空间或写入权限后重试。"));
        });
    }
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dialog, [&] {
        auto date = when.dateTime();
        date.setTime(QTime(date.time().hour(), date.time().minute()));
        if (text.text().trimmed().isEmpty() || date <= QDateTime::currentDateTime()) {
            hint.setText(QStringLiteral("请输入提醒内容，并选择未来时间。"));
            return;
        }
        if (repeat.currentIndex() == 2)
            while (date.date().dayOfWeek() > 5)
                date = date.addDays(1);
        if (m_store.write(reminderKey, {{"text", text.text().trimmed()},
                                        {"next", date.toSecsSinceEpoch()},
                                        {"repeat", repeat.currentIndex()},
                                        {"time", date.time().toString("HH:mm")}}))
            dialog.accept();
        else
            hint.setText(QStringLiteral("保存失败，请检查磁盘空间或写入权限后重试。"));
    });
    form->addRow(&buttons);
    if (dialog.exec() == QDialog::Accepted) {
        m_pending = false;
        m_bubble.hide();
        checkReminder();
    }
}

void Yard::checkReminder() {
    m_clock.stop();
    if (suspended())
        return;
    const auto r = m_store.read(reminderKey);
    if (r.isEmpty())
        return;
    const auto remaining = r["next"].toInteger() - nowSeconds();
    if (remaining > 0) {
        m_clock.start(int(std::min<qint64>(60, remaining) * 1000));
        return;
    }
    if (m_pending)
        return;
    m_pending = true;
    m_visit.finish();
    if (m_quiet)
        return;
    if (m_hidden) {
        if (!m_testing && m_tray.supportsMessages())
            m_tray.showMessage(QStringLiteral("%1提醒你").arg(m_name), r["text"].toString());
    } else {
        m_pet.play("alert");
        showBubble(r["text"].toString(), true);
    }
}

void Yard::completeReminder(bool snooze) {
    auto r = m_store.read(reminderKey);
    if (r.isEmpty())
        return;
    if (snooze)
        r["next"] = nowSeconds() + 600;
    else if (r["repeat"].toInt()) {
        auto date = QDateTime::currentDateTime();
        date.setTime(QTime::fromString(r["time"].toString(), "HH:mm"));
        if (date <= QDateTime::currentDateTime())
            date = date.addDays(1);
        while (r["repeat"].toInt() == 2 && date.date().dayOfWeek() > 5)
            date = date.addDays(1);
        r["next"] = date.toSecsSinceEpoch();
    } else
        r = {};
    if (!m_store.write(reminderKey, r))
        return;
    m_bubble.hide();
    m_pending = false;
    checkReminder();
}

bool Yard::canVisit() const {
    return !m_quiet && !m_pending && !suspended() && !m_visit.active();
}

void Yard::invite() {
    if (!canVisit()) {
        QMessageBox::information(nullptr, QStringLiteral("宠物串门"),
                                 QStringLiteral("请先结束当前拜访、处理提醒或关闭安静模式。"));
        return;
    }
    const auto addresses = Visit::addresses();
    QStringList options;
    for (const auto &address : addresses)
        options << address.toString();
    if (options.isEmpty()) {
        QMessageBox::information(nullptr, QStringLiteral("宠物串门"),
                                 QStringLiteral("没有可用的局域网 IPv4 地址。"));
        return;
    }
    bool ok = true;
    const auto address =
        options.size() == 1
            ? options.first()
            : QInputDialog::getItem(nullptr, QStringLiteral("接待宠物"),
                                    QStringLiteral("选择和好友同一局域网的地址"), options, 0, false, &ok);
    if (!ok || !canVisit())
        return;
    setHidden(false);
    const auto ticket = m_visit.invite(QHostAddress(address));
    if (ticket.isEmpty())
        return;
    QApplication::clipboard()->setText(ticket);
    QMessageBox box(
        QMessageBox::Information, QStringLiteral("邀请已复制"),
        QStringLiteral(
            "把邀请发给好友，在对方的「用邀请去做客」中粘贴。邀请两分钟内有效，宠物会停留约半分钟。"),
        QMessageBox::Ok);
    box.setDetailedText(ticket);
    box.exec();
}

void Yard::travel() {
    if (!canVisit()) {
        QMessageBox::information(nullptr, QStringLiteral("宠物串门"),
                                 QStringLiteral("请先结束当前拜访、处理提醒或关闭安静模式。"));
        return;
    }
    bool ok = false;
    const QString invitation =
        QInputDialog::getText(nullptr, QStringLiteral("去好友家做客"),
                              QStringLiteral("粘贴好友给你的 yard:// 邀请"), QLineEdit::Normal, {}, &ok);
    if (ok && canVisit() && !invitation.trimmed().isEmpty())
        m_visit.travel(invitation, m_pet.species());
}
