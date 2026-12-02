#include <algorithm>
#include <cmath>
#include <QScreen>
#include <QTemporaryDir>
#include <QComboBox>
#include <QAbstractItemView>
#include <QEventLoop>
#include "yard.h"
#include "reminders.h"
#include <QApplication>
#include <QCheckBox>
#include <QCalendarWidget>
#include <QTableView>
#include <QMouseEvent>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QToolButton>
#include <QRadioButton>
#include <QTreeWidget>

namespace {
void checkRoundedPopup(QWidget *popup) {
    if (!popup->windowFlags().testFlag(Qt::NoDropShadowWindowHint))
        qFatal("Reminder popups must disable the native window shadow");
    const auto image = popup->grab().toImage();
    for (bool right : {false, true}) {
        for (bool bottom : {false, true}) {
            auto sample = [&](qreal x, qreal y) {
                const int dx = qFloor(x * image.devicePixelRatio());
                const int dy = qFloor(y * image.devicePixelRatio());
                return image.pixelColor(right ? image.width() - 1 - dx : dx,
                                        bottom ? image.height() - 1 - dy : dy);
            };
            if (sample(0, 0).alpha() > 64 || sample(7, 7).alpha() < 240)
                qFatal("Expected a transparent exterior and an opaque popup interior");
            for (qreal angle : {0.2, 0.5, 0.8, 1.1, 1.4}) {
                const auto color = sample(6 - 5.5 * std::cos(angle), 6 - 5.5 * std::sin(angle));
                if (color.alpha() < 75 || color.red() > 219)
                    qFatal("Popup border missing along its corner arc");
            }
        }
    }
}
}

int testManagement(Yard &yard, Store &store) {
    int errors = 0;
    auto check = [&](bool ok, const char *msg) {
        if (!ok) {
            qWarning() << msg;
            ++errors;
        }
    };
    const auto now = QDateTime::currentSecsSinceEpoch();
    const QJsonObject legacy{{"text", QStringLiteral("浇花")}, {"next", now + 3600}, {"repeat", 0}};
    store.write("reminder", legacy);
    yard.openManagement();
    Home *home = nullptr;
    for (auto *w : QApplication::topLevelWidgets())
        if (w->objectName() == "management")
            home = qobject_cast<Home *>(w);
    if (!home)
        return 1;
    auto button = [&](const char *id) { return home->findChild<QPushButton *>(id); };
    auto *profile = button("page0");
    auto hasOrangeBorder = [](QPushButton *button) {
        const auto image = button->grab().toImage();
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const auto color = image.pixelColor(x, y);
                if (color.red() > color.green() + 28 && color.green() > color.blue() + 25)
                    return true;
            }
        return false;
    };
    profile->setFocus(Qt::TabFocusReason);
    auto *tasksPage = button("page1");
    for (auto *target : {tasksPage, tasksPage, profile}) {
        const auto center = target->rect().center();
        QMouseEvent down(QEvent::MouseButtonPress, center, target->mapToGlobal(center),
                         Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent up(QEvent::MouseButtonRelease, center, target->mapToGlobal(center),
                       Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(target, &down);
        check(target->isDown() && !hasOrangeBorder(target), "no orange outline while the mouse is held");
        QApplication::sendEvent(target, &up);
        check(target->isChecked() && !hasOrangeBorder(target), "released navigation item stays selected without orange");
    }
    auto *name = home->findChild<QLineEdit *>("petName");
    auto *allow = home->findChild<QCheckBox *>("allowVisits");
    auto *tree = home->findChild<QTreeWidget *>("taskList");
    auto *calf = home->findChild<QToolButton *>("calf");
    check(allow->isChecked() && tree->topLevelItemCount() == 1, "existing user gets visits by default and keeps old reminder");
    calf->click();
    name->setText(QString(17, QChar(u'牛')));
    check(!button("confirm")->isEnabled(), "management rejects invalid names");
    name->setText(QStringLiteral(" 花卷 "));
    button("confirm")->click();
    check(yard.pet().species() == "calf" && yard.pet().title().endsWith(QStringLiteral("花卷")) &&
          store.read("pet")["name"] == QStringLiteral("花卷"), "profile saved and applied live");
    if (qEnvironmentVariableIsSet("DESKPET_HOME_CAPTURE"))
        check(home->grab().save(qEnvironmentVariable("DESKPET_HOME_CAPTURE")), "home captured");
    button("page2")->click();
    allow->click();
    if (qEnvironmentVariableIsSet("DESKPET_SWITCH_CAPTURE"))
        home->grab().save(qEnvironmentVariable("DESKPET_SWITCH_CAPTURE"));
    check(store.read("pet")["visitsAllowed"] == false, "disable visits is persisted immediately");
    home->close();
    yard.openManagement();
    check(home->isVisible() && !allow->isChecked(), "reopening reuses the home window");
    button("page1")->click();
    auto edit = [&](const char *command, const QString &text) {
        QTimer::singleShot(0, home, [text, command] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog || dialog->objectName() != "taskEditor")
                qFatal("Missing task editor");
            auto *duration = dialog->findChild<QComboBox *>("bubbleDuration");
            if (!duration || duration->count() != 5 ||
                duration->currentData().toInt() != (QString::fromLatin1(command) == "addTask" ? 60 : 300))
                qFatal("Duration must default to one minute and survive editing");
            for (int seconds : {30, 60, 120, 300, 600})
                if (duration->findData(seconds) < 0)
                    qFatal("Missing duration choice");
            dialog->resize(dialog->width() + 24, dialog->height());
            duration->showPopup();
            auto *listPopup = duration->view()->window();
            const auto available = duration->screen()->availableGeometry();
            const int width = std::min(duration->width(), available.width());
            const int fieldX = duration->mapToGlobal(QPoint()).x();
            const int left = std::clamp(fieldX, available.left(), available.right() + 1 - width);
            if (!listPopup->isVisible() || listPopup->width() != width || listPopup->x() != left)
                qFatal("Duration list must align with the field and fit on screen");
            checkRoundedPopup(listPopup);
            if (qEnvironmentVariableIsSet("DESKPET_DURATION_CAPTURE"))
                listPopup->grab().save(qEnvironmentVariable("DESKPET_DURATION_CAPTURE"));
            duration->hidePopup();
            duration->setCurrentIndex(duration->findData(300));
            dialog->findChild<QLineEdit *>()->setText(text);
            dialog->findChild<QCheckBox *>()->setChecked(true);
            for (auto *radio : dialog->findChildren<QRadioButton *>())
                if (radio->text() == QStringLiteral("每小时"))
                    radio->click();
            if (qEnvironmentVariableIsSet("DESKPET_EDITOR_CAPTURE"))
                dialog->grab().save(qEnvironmentVariable("DESKPET_EDITOR_CAPTURE"));
            auto *field = dialog->findChild<QDateTimeEdit *>();
            const auto originalTime = field->dateTime();
            const auto today = QDate::currentDate();
            const auto saturday = today.addDays(7 + (6 - today.dayOfWeek() + 7) % 7);
            field->setDate(saturday);
            auto *hint = dialog->findChild<QLabel *>("taskHint");
            auto checkHint = [&](const QDate &date) {
                if (!hint->text().contains(date.toString("yyyy-MM-dd")) ||
                    !hint->text().contains(QStringLiteral("%1 天后").arg(today.daysTo(date))))
                    qFatal("Reminder preview must show the effective occurrence");
            };
            checkHint(saturday);
            for (auto *radio : dialog->findChildren<QRadioButton *>())
                if (radio->text() == QStringLiteral("工作日"))
                    radio->click();
            checkHint(saturday.addDays(2));
            for (auto *radio : dialog->findChildren<QRadioButton *>())
                if (radio->text() == QStringLiteral("每小时"))
                    radio->click();
            field->setDateTime(originalTime);
            const QRect icon(field->width() - 28, field->height() / 2 - 6, 16, 12);
            const auto closedArrow = field->grab(icon).toImage();
            auto settleArrow = [] {
                QEventLoop wait;
                QTimer::singleShot(220, &wait, &QEventLoop::quit);
                wait.exec();
            };
            const QPoint point(field->width() - 16, field->height() / 2);
            QMouseEvent press(QEvent::MouseButtonPress, point, field->mapToGlobal(point),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(field, &press);
            auto *calendar = field->calendarWidget();
            settleArrow();
            if (field->grab(icon).toImage() == closedArrow)
                qFatal("Arrow must rotate when the calendar opens");
            if (!calendar->isVisible())
                qFatal("The inset date arrow must open the calendar");
            if (calendar->window()->width() != field->width())
                qFatal("Calendar popup width %d differs from field width %d", calendar->window()->width(), field->width());
            checkRoundedPopup(calendar->window());
            auto *view = calendar->findChild<QTableView *>();
            if (field->minimumDate() != QDate::currentDate() || calendar->minimumDate() != field->minimumDate())
                qFatal("Reminder dates must start today");
            const auto first = QDate(calendar->yearShown(), calendar->monthShown(), 1);
            if (calendar->findChild<QToolButton *>("previousMonth")->isEnabled() != (first > field->minimumDate()))
                qFatal("Previous month availability must follow the date range");
            // Always hover a selectable future cell, even when today is month-end.
            if (QDate::currentDate().day() > 1)
                calendar->showNextMonth();
            const auto hoverPoint = view->visualRect(view->model()->index(2, 3)).center();
            const auto before = view->viewport()->grab().toImage();
            QMouseEvent move(QEvent::MouseMove, hoverPoint, view->viewport()->mapToGlobal(hoverPoint),
                             Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(view->viewport(), &move);
            if (before == view->viewport()->grab().toImage() && view->currentIndex() != view->model()->index(2, 3))
                qFatal("Hovering a date must highlight it");
            if (qEnvironmentVariableIsSet("DESKPET_CALENDAR_CAPTURE"))
                calendar->window()->grab().save(qEnvironmentVariable("DESKPET_CALENDAR_CAPTURE"));
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QApplication::sendEvent(calendar->window(), &escape);
            settleArrow();
            if (field->grab(icon).toImage() != closedArrow)
                qFatal("Arrow must return to its initial angle when the calendar closes");
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            for (auto *b : buttons->buttons())
                if (buttons->buttonRole(b) == QDialogButtonBox::AcceptRole) {
                    b->click();
                    return;
                }
        });
        button(command)->click();
    };
    edit("addTask", QStringLiteral("休息一下"));
    check(tree->topLevelItemCount() == 2 && Reminders::list(store).size() == 2, "creating preserves legacy task");
    check(Reminders::list(store).first()["repeat"] == 4, "hourly frequency saved from editor");
    tree->setCurrentItem(tree->topLevelItem(0));
    edit("editTask", QStringLiteral("站起来活动"));
    check(tree->topLevelItem(0)->text(0) == QStringLiteral("站起来活动"), "edited selected task");
    QTimer::singleShot(0, home, [] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            qFatal("Missing delete confirmation");
        for (auto *b : box->buttons())
            if (box->buttonRole(b) == QMessageBox::DestructiveRole) {
                b->click();
                return;
            }
    });
    button("deleteTask")->click();
    auto tasks = Reminders::list(store);
    check(tasks.size() == 1 && tasks.first()["text"] == legacy["text"], "deleting selected task preserves other tasks");
    auto due = legacy;
    due["next"] = now - 10;
    Reminders::replace(store, "legacy", due);
    due["next"] = now - 5;
    due["repeat"] = 1;
    due["time"] = "09:00";
    Reminders::replace(store, {}, due);
    yard.checkReminder();
    yard.completeReminder();
    check(yard.due(), "second overdue reminder shown after first confirmed");
    yard.completeReminder();
    tasks = Reminders::list(store);
    check(!yard.due() && tasks.size() == 1 && tasks.first()["next"].toInteger() > now, "completed one-off and repeating reminders are independent");
    for (int mode : {3, 4}) {
        const int interval = mode == 3 ? 1800 : 3600;
        const auto start = now - interval * 3 - 60;
        store.write("reminder", {{"text", "break"}, {"next", start}, {"repeat", mode}});
        yard.checkReminder();
        yard.completeReminder();
        check(Reminders::list(store).first()["next"].toInteger() == start + 4 * interval,
              "missed interval reminders keep cadence and skip past slots");
    }
    QAction *toggle = nullptr;
    for (auto *widget : QApplication::topLevelWidgets())
        if ((toggle = widget->findChild<QAction *>("togglePet")))
            break;
    if (!toggle)
        return 1;
    QStringList notified;
    QObject observer;
    QObject::connect(&yard, &Yard::trayReminderDue, &observer, [&](const QString &text) { notified << text; });
    store.write("reminder", {{"text", "first"}, {"next", now - 1}});
    toggle->trigger();
    Reminders::replace(store, {}, {{"text", "second"}, {"next", QDateTime::currentSecsSinceEpoch() + 1}});
    yard.checkReminder();
    QEventLoop waitForTray;
    QTimer::singleShot(1600, &waitForTray, &QEventLoop::quit);
    waitForTray.exec();
    yard.checkReminder();
    check(notified == QStringList{"first", "second"} && Reminders::list(store).size() == 2,
          "hidden pet notifies later tasks once while both remain pending");
    toggle->trigger();
    Home restored(store, false);
    check(!restored.findChild<QCheckBox *>("allowVisits")->isChecked() &&
          restored.findChild<QToolButton *>("calf")->isChecked(), "reopening store restores settings");
    return errors ? 1 : 0;
}

int testNeighborhood(QApplication &app) {
    Visit guest, host;
    Neighborhood visitor(guest, 0), receiver(host, 0);
    visitor.setSpecies("calf");
    receiver.setSpecies("pony");
    visitor.setEnabled(true);
    receiver.setEnabled(true);
    bool onGuest = false, onHost = false;
    auto check = [&] {
        if (!onGuest || !onHost)
            return;
        QTimer::singleShot(0, &app, [&] {
            receiver.setEnabled(false);
            if (receiver.localPort() || host.busy() || !host.invite(QHostAddress::LocalHost).isEmpty())
                app.exit(4);
        });
    };
    QObject::connect(&guest, &Visit::arrived, &app, [&](bool outgoing, const QString &species) {
        onGuest = outgoing && species == "calf";
        check();
    });
    QObject::connect(&host, &Visit::arrived, &app, [&](bool outgoing, const QString &species) {
        onHost = !outgoing && species == "calf";
        check();
    });
    QObject::connect(&guest, &Visit::ended, &app, [&] {
        visitor.setEnabled(false);
        receiver.setEnabled(true);
        const auto ticket = host.invite(QHostAddress::LocalHost);
        const bool blocked = !ticket.isEmpty() && !guest.travel(ticket, "calf") && !guest.busy();
        receiver.setEnabled(false);
        app.exit(blocked && !host.busy() && onHost && onGuest ? 0 : 5);
    });
    QTimer::singleShot(0, &app, [&] {
        visitor.knock({QHostAddress::LocalHost}, receiver.localPort());
    });
    QTimer::singleShot(5000, &app, [&] { app.exit(6); });
    return app.exec();
}

int testReminderBubble(QApplication &app) {
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    Store store(temp.path());
    store.write("pet", {{"species", "pony"}, {"name", QStringLiteral("栗子")}, {"introduced", true},
                        {"visitsAllowed", false}});
    const auto now = QDateTime::currentSecsSinceEpoch();
    Reminders::replace(store, {}, {{"text", "dismiss with Esc"}, {"next", now - 3}});
    Reminders::replace(store, {}, {{"text", QStringLiteral("起来走走，休息一下。")}, {"next", now - 2}, {"bubbleSeconds", 30}});
    Reminders::replace(store, {}, {{"text", QStringLiteral("喝杯水")}, {"next", now - 1}, {"repeat", 3}});
    Yard yard(store);
    QWidget *bubble = nullptr;
    for (auto *widget : QApplication::topLevelWidgets())
        if (widget->objectName() == "petBubble")
            bubble = widget;
    if (!bubble || !bubble->isVisible() || !yard.due())
        return 2;
    auto *confirm = bubble->findChild<QPushButton *>("confirmBubble");
    if (!confirm || !confirm->isVisible())
        return 3;
    // Esc on a pending reminder must dismiss that occurrence and advance the queue.
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(bubble, &escape);
    if (!bubble->isVisible() || Reminders::list(store).size() != 2)
        return 7;
    if (qEnvironmentVariableIsSet("DESKPET_BUBBLE_CAPTURE"))
        bubble->grab().save(qEnvironmentVariable("DESKPET_BUBBLE_CAPTURE"));
    QTimer::singleShot(29000, Qt::PreciseTimer, &app, [&] {
        if (!bubble->isVisible() || Reminders::list(store).size() != 2)
            app.exit(4);
    });
    QTimer::singleShot(31000, Qt::PreciseTimer, &app, [&] {
        if (!bubble->isVisible() || Reminders::list(store).size() != 1) {
            app.exit(5);
            return;
        }
        const auto due = QDateTime::currentSecsSinceEpoch() + 3;
        Reminders::replace(store, {}, {{"text", "scheduled after startup"}, {"next", due}});
        confirm->click();
        const auto tasks = Reminders::list(store);
        if (bubble->isVisible() || yard.due() || tasks.size() != 2 ||
            tasks.first()["next"].toInteger() != due) {
            app.exit(6);
            return;
        }
        QTimer::singleShot(5500, Qt::PreciseTimer, &app, [&] {
            if (!bubble->isVisible() || !yard.due() || !confirm->isVisible()) {
                app.exit(8);
                return;
            }
            confirm->click();
            app.exit(Reminders::list(store).size() == 1 && !bubble->isVisible() ? 0 : 9);
        });
    });
    return app.exec();
}
