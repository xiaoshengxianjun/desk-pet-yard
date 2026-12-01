#include "yard.h"
#include "pettype.h"
#include "reminders.h"
#include <QActionGroup>
#include <QApplication>
#include <QHBoxLayout>
#include <QFrame>
#include <QDateTime>
#include <QScreen>
#include <QVBoxLayout>
#include <algorithm>

#ifdef Q_OS_MACOS
void configurePetPanel(QWindow *window);
#endif

namespace {
qint64 nowSeconds() { return QDateTime::currentSecsSinceEpoch(); }
} // namespace

Yard::Yard(Store &store, bool testing) : Yard(store, store.read("pet"), testing) {}

Yard::Yard(Store &store, const QJsonObject &prefs, bool testing)
    : m_store(store), m_pet(prefs["species"].toString(), prefs["scalePercent"].toInt(defaultPetScale)),
      m_bubble(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
      m_testing(testing) {
    m_name = prefs["name"].toString();
    m_pet.setTitle(QStringLiteral("桌角小宠 · %1").arg(m_name));
    m_visitsAllowed = prefs["visitsAllowed"].toBool(true);
    m_neighborhood.setSpecies(m_pet.species());
    m_quiet = prefs["quiet"].toBool();
    m_lastMeal = prefs["meal"].toInteger();
    m_pet.restoreHome(prefs["home"].toObject());
    m_pet.setQuiet(m_quiet);
    m_bubble.setWindowTitle(QStringLiteral("桌角小宠 · 提醒"));
    m_bubble.setAttribute(Qt::WA_ShowWithoutActivating);
#ifdef Q_OS_MACOS
    m_bubble.setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
    m_bubble.setAttribute(Qt::WA_TranslucentBackground);
    m_bubble.setObjectName("petBubble");
    m_bubble.setStyleSheet(QStringLiteral(R"(
        QFrame#bubbleCard { background: #fffdf6; border: 1px solid #b5c7b0; border-radius: 14px; }
        QLabel { color: #294432; background: transparent; font-size: 14px; }
        QLabel#bubbleTitle { color: #526b54; font-size: 12px; font-weight: bold; }
        QPushButton { background: transparent; color: #426247; border: 1px solid transparent;
                      border-radius: 6px; padding: 4px 10px; }
        QPushButton:hover { background: #edf2e9; }
        QPushButton#confirmBubble { background: #365f46; color: white; }
        QPushButton#confirmBubble:hover { background: #284d37; }
        QPushButton:focus { border-color: #b67b3c; }
    )"));
    auto *shell = new QVBoxLayout(&m_bubble);
    shell->setContentsMargins(0, 0, 0, 0);
    auto *card = new QFrame(&m_bubble);
    card->setObjectName("bubbleCard");
    shell->addWidget(card);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(7);
    auto *title = new QLabel(QStringLiteral("定时提醒"), card);
    title->setObjectName("bubbleTitle");
    layout->addWidget(title);
    m_message = new QLabel(card);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setWordWrap(true);
    m_message->setFixedWidth(206);
    layout->addWidget(m_message);
    auto *buttons = new QHBoxLayout;
    m_done = new QPushButton(QStringLiteral("确认"));
    m_done->setObjectName("confirmBubble");
    buttons->addStretch();
    buttons->addWidget(m_done);
    layout->addLayout(buttons);
    connect(m_done, &QPushButton::clicked, this, [this] { completeReminder(); });
    connect(&m_bubble, &QDialog::rejected, this, [this] {
        if (m_pending)
            completeReminder();
    });
    m_bubbleTimer.setSingleShot(true);
    m_bubbleTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_bubbleTimer, &QTimer::timeout, this, [this] {
        if (m_bubble.isVisible() && m_done->isVisible() && m_pending)
            completeReminder();
        else
            m_bubble.hide();
    });

    buildMenu();
    connect(&m_pet, &PetWindow::feedRequested, this, &Yard::feed);
    connect(&m_pet, &PetWindow::homeChanged, this, &Yard::savePrefs);
    connect(&m_pet, &PetWindow::menuRequested, this, &Yard::openPetMenu);
    connect(&m_visit, &Visit::arrived, this, [this](bool outgoing, const QString &species) {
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
            m_guestPopup = std::make_unique<PetMenu>(*m_guest);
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
        if (m_away && !m_hidden && !suspended())
            m_pet.showPet();
        m_away = false;
    });
    m_tray.setIcon(QIcon(petType(m_pet.species()).assetBase() + "-portrait.png"));
    m_tray.setToolTip(QStringLiteral("桌角小宠 · %1\n点击宠物投喂，右键打开菜单").arg(m_name));
    m_tray.setContextMenu(&m_menu);
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger && m_hidden)
            setHidden(false);
    });
    connect(this, &Yard::trayReminderDue, this, [this](const QString &text) {
        if (!m_testing && m_tray.supportsMessages())
            m_tray.showMessage(QStringLiteral("%1提醒你").arg(m_name), text);
    });
    connect(&m_tray, &QSystemTrayIcon::messageClicked, this, [this] {
        setHidden(false);
        if (m_pending)
            showBubble(m_pendingText, true);
    });
    if (!m_testing && QSystemTrayIcon::isSystemTrayAvailable())
        m_tray.show();
    m_pet.showPet();
    m_clock.setSingleShot(true);
    connect(&m_clock, &QTimer::timeout, this, &Yard::checkReminder);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this] { checkReminder(); });
    checkReminder();
    if (!prefs.contains("introduced") && !m_testing && !m_pending) {
        showBubble(QStringLiteral("我是%1。点我可以投喂，右键可以打开桌面宠物管理。").arg(m_name));
        savePrefs();
    }
}
Yard::~Yard() {
    m_clock.stop();
    m_bubbleTimer.stop();
    m_pet.hidePet();
    m_visit.disconnect(this);
    m_neighborhood.setEnabled(false);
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
    m_menu.setTitle(QStringLiteral("桌角小宠"));
    m_identity = m_menu.addSection(QStringLiteral("%1 · 桌角小宠").arg(QString(m_name).replace('&', "&&")));
    m_menu.addAction(QStringLiteral("桌面宠物管理…"), this, &Yard::openManagement)->setObjectName("openManagement");
    m_menu.addSeparator();
    m_menu.addAction(QStringLiteral("投喂"), this, &Yard::feed);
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
            applyProfile(m_name, type.species);
            if (m_home)
                m_home->selectSpecies(type.species);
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
    reminders->addAction(QStringLiteral("新建提醒…"), this, [this] {
        openManagement();
        m_home->newReminder();
    })->setObjectName("editReminder");
    reminders->addAction(QStringLiteral("查看待处理提醒"), this, [this] {
        if (m_away)
            m_visit.finish();
        setHidden(false);
        if (m_pending)
            showBubble(m_pendingText, true);
        else
            showBubble(QStringLiteral("暂时没有到期提醒。"));
    });
    m_menu.addSeparator();
    m_quietItem = m_menu.addAction(QStringLiteral("安静模式"));
    m_quietItem->setObjectName("quiet");
    m_quietItem->setCheckable(true);
    m_quietItem->setChecked(m_quiet);
    connect(m_quietItem, &QAction::toggled, this, &Yard::setQuiet);
    auto *location = m_menu.addMenu(QStringLiteral("桌面位置"));
    m_show = location->addAction(QStringLiteral("收起宠物"));
    m_show->setObjectName("togglePet");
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
    auto *quit = m_menu.addAction(QStringLiteral("退出桌角小宠"), qApp, &QCoreApplication::quit);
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
    if (hidden && !m_testing && !QSystemTrayIcon::isSystemTrayAvailable()) {
        showBubble(QStringLiteral("系统托盘不可用，宠物会留在桌面。"));
        return;
    }
    if (hidden == m_hidden)
        return;
    m_hidden = hidden;
    updateVisits();
    if (hidden) {
        m_bubble.hide();
        m_pet.hidePet();
    } else if (!m_away && !suspended())
        m_pet.showPet();
    m_show->setText(hidden ? QStringLiteral("显示宠物") : QStringLiteral("收起宠物"));
    if (!hidden) {
        m_trayOccurrences.clear();
        m_pending = false;
    }
    checkReminder();
}

void Yard::setQuiet(bool quiet) {
    m_quiet = quiet;
    updateVisits();
    m_pet.setQuiet(quiet);
    if (quiet) {
        m_bubble.hide();
    } else if (m_pending && !m_hidden)
        showBubble(m_pendingText, true);
    checkReminder();
    savePrefs();
}

void Yard::setSuspended(bool pause, PauseSource source) {
    const bool wasSuspended = suspended();
    m_pauses.setFlag(source, pause);
    if (suspended() == wasSuspended)
        return;
    updateVisits();
    if (suspended()) {
        m_popup->close();
        m_bubble.hide();
        m_pet.hidePet();
        m_clock.stop();
    } else {
        if (!m_hidden)
            m_pet.showPet();
        if (m_pending && !m_hidden && !m_quiet)
            showBubble(m_pendingText, true);
        checkReminder();
    }
}

void Yard::showBubble(const QString &message, bool buttons) {
    if (m_testing || suspended() || (m_pending && !buttons))
        return;
    const bool alreadyShowing = buttons && m_bubble.isVisible() && m_done->isVisible() &&
                                m_bubbleTimer.isActive();
    m_bubble.findChild<QLabel *>("bubbleTitle")->setVisible(buttons);
    m_message->setText(message);
    m_done->setVisible(buttons);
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
#ifdef Q_OS_MACOS
    // Keep the notification on the same Spaces as its pet while another app is active.
    if (QGuiApplication::platformName() == "cocoa")
        configurePetPanel(m_bubble.windowHandle());
#endif
    if (!alreadyShowing)
        m_bubbleTimer.start(buttons ? m_bubbleSeconds * 1000 : 4200);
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

void Yard::openManagement() {
    if (!m_home) {
        m_home = std::make_unique<Home>(m_store, false);
        connect(m_home.get(), &Home::profileSaved, this, &Yard::applyProfile);
        connect(m_home.get(), &Home::visitsChanged, this, [this](bool enabled) {
            m_visitsAllowed = enabled;
            updateVisits();
        });
        connect(m_home.get(), &Home::tasksChanged, this, &Yard::checkReminder);
    }
    m_home->present();
}

void Yard::applyProfile(const QString &name, const QString &species) {
    const auto &type = petType(species);
    m_name = name;
    if (m_pet.species() != species) {
        m_visit.finish();
        m_neighborhood.setSpecies(species);
        m_pet.setAppearance(species, m_pet.scalePercent());
    }
    m_pet.setTitle(QStringLiteral("桌角小宠 · %1").arg(name));
    m_identity->setText(QStringLiteral("%1 · 桌角小宠").arg(QString(name).replace('&', "&&")));
    m_menu.findChild<QAction *>("pet-" + species)->setChecked(true);
    m_tray.setIcon(QIcon(type.assetBase() + "-portrait.png"));
    m_tray.setToolTip(QStringLiteral("桌角小宠 · %1\n点击宠物投喂，右键打开菜单").arg(name));
}

void Yard::updateVisits() {
    m_neighborhood.setEnabled(m_visitsAllowed && !m_hidden && !m_quiet && !m_pending && !suspended() && !m_testing);
}

void Yard::checkTrayReminders(const QList<QJsonObject> &tasks, qint64 now) {
    QHash<QString, qint64> occurrences;
    qint64 nextWake = 0;
    for (const auto &task : tasks) {
        const auto due = task["next"].toInteger();
        if (due > now) {
            if (!nextWake || due < nextWake)
                nextWake = due;
            break; // Tasks are sorted by their next due time.
        }
        const auto id = task["id"].toString();
        qint64 occurrence = due;
        const int interval = Reminders::intervalSeconds(task["repeat"].toInt());
        if (interval) {
            const auto anchor = task.value("anchor").toInteger(due);
            occurrence = now - (now - anchor) % interval;
            if (!nextWake || occurrence + interval < nextWake)
                nextWake = occurrence + interval;
        }
        if (!m_quiet) {
            if (m_trayOccurrences.value(id, -1) != occurrence)
                emit trayReminderDue(task["text"].toString());
            occurrences.insert(id, occurrence);
        }
    }
    m_trayOccurrences.swap(occurrences);
    m_pending = !tasks.isEmpty() && tasks.first()["next"].toInteger() <= now;
    if (m_pending) {
        const auto &first = tasks.first();
        m_pendingId = first["id"].toString();
        m_pendingText = first["text"].toString();
        m_bubbleSeconds = Reminders::bubbleSeconds(first);
    } else {
        m_pendingId.clear();
    }
    if (m_home && m_home->isVisible())
        m_home->refreshTasks();
    if (nextWake)
        m_clock.start(int(std::min<qint64>(60, nextWake - now) * 1000));
}

void Yard::checkReminder() {
    m_clock.stop();
    if (suspended())
        return;
    const auto tasks = Reminders::list(m_store);
    const auto now = nowSeconds();
    if (m_hidden) {
        checkTrayReminders(tasks, now);
        return;
    }
    // Keep the visible reminder stable if another task becomes due while it is on screen.
    for (const auto &r : tasks)
        if (m_pending && r["id"] == m_pendingId && r["text"] == m_pendingText && r["next"].toInteger() <= now) {
            const auto interval = Reminders::intervalSeconds(r["repeat"].toInt());
            if (!interval)
                return;
            if (now < m_nextAlert) {
                m_clock.start(int(std::min<qint64>(60, m_nextAlert - now) * 1000));
                return;
            }
            break;
        }
    if (m_pending) {
        m_pending = false;
        m_pendingId.clear();
        m_bubble.hide();
    }
    if (!tasks.isEmpty()) {
        const auto &r = tasks.first();
        const auto remaining = r["next"].toInteger() - now;
        if (remaining > 0) {
            m_clock.start(int(std::min<qint64>(60, remaining) * 1000));
        } else {
            m_pending = true;
            m_pendingId = r["id"].toString();
            m_bubbleSeconds = Reminders::bubbleSeconds(r);
            m_pendingText = r["text"].toString();
            const auto interval = Reminders::intervalSeconds(r["repeat"].toInt());
            if (interval) {
                const auto anchor = r.value("anchor").toInteger(r["next"].toInteger());
                m_nextAlert = now + interval - (now - anchor) % interval;
                m_clock.start(int(std::min<qint64>(60, m_nextAlert - now) * 1000));
            }
            if (m_home)
                m_home->refreshTasks();
            updateVisits();
            if (m_quiet)
                return;
            m_pet.play("alert");
            showBubble(m_pendingText, true);
            return;
        }
    }
    updateVisits();
}

void Yard::completeReminder() {
    if (!m_pending)
        return;
    for (auto r : Reminders::list(m_store)) {
        if (r["id"] != m_pendingId)
            continue;
        const int interval = Reminders::intervalSeconds(r["repeat"].toInt());
        const auto anchor = r.value("anchor").toInteger(r["next"].toInteger());
        if (interval) {
            const auto now = nowSeconds();
            r["next"] = anchor + ((now - anchor) / interval + 1) * interval;
            r.remove("anchor");
        } else if (r["repeat"].toInt()) {
            auto now = QDateTime::currentDateTime();
            auto date = now;
            date.setTime(QTime::fromString(r["time"].toString(), "HH:mm"));
            if (date <= now)
                date = date.addDays(1);
            while (r["repeat"].toInt() == 2 && date.date().dayOfWeek() > 5)
                date = date.addDays(1);
            r["next"] = date.toSecsSinceEpoch();
        } else
            r = {};
        if (!Reminders::replace(m_store, m_pendingId, r)) {
            showBubble(m_pendingText + QStringLiteral("\n未能保存，请检查磁盘空间后点击确认重试。"), true);
            m_bubbleTimer.stop();
            return;
        }
        break;
    }
    checkReminder();
    if (m_home)
        m_home->refreshTasks();
}
