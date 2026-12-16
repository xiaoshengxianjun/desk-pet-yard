#include "../src/adoption.h"
#include "../src/yard.h"
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QToolButton>
#include <QWindow>
#include <functional>

namespace {
struct Form {
    QDialog *window;
    QToolButton *chestnut;
    QToolButton *calf;
    QLineEdit *name;
    QPushButton *confirm;
};

bool openWith(Store &store, const std::function<void(Form)> &interact) {
    QObject lifetime;
    QTimer::singleShot(0, &lifetime, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != "adoption")
            qFatal("Expected the top-level adoption window");
        for (auto *window : QGuiApplication::topLevelWindows())
            if (qobject_cast<PetWindow *>(window))
                qFatal("Desktop pet was created before adoption");
        Form form{dialog, dialog->findChild<QToolButton *>("pony"),
                  dialog->findChild<QToolButton *>("calf"), dialog->findChild<QLineEdit *>("petName"),
                  dialog->findChild<QPushButton *>("confirm")};
        if (!form.chestnut || !form.calf || !form.name || !form.confirm)
            qFatal("Missing adoption controls");
        interact(form);
        if (dialog->isVisible())
            dialog->reject();
    });
    return ensurePetAdopted(store);
}
} // namespace

int testAdoption() {
    int errors = 0;
    auto check = [&](bool ok, const char *message) {
        if (!ok) {
            qWarning() << "FAIL:" << message;
            ++errors;
        }
    };
    QTemporaryDir dir;
    if (!dir.isValid())
        return 1;
    const auto nickname = QStringLiteral("南风🐴");
    {
        Store store(dir.path());
        bool opened = false;
        check(!openWith(store, [&](Form f) {
            opened = true;
            check(!f.confirm->isEnabled() && !f.chestnut->isChecked() && !f.calf->isChecked(),
                  "first launch asks for a pet and name");
            f.name->setText(nickname);
            check(!f.confirm->isEnabled(), "name alone is insufficient");
            f.chestnut->click();
            check(f.confirm->isEnabled(), "valid selection and name");
            f.window->resize(660, 400);
            auto *scroll = f.window->findChild<QScrollArea *>("profileScroll");
            check(scroll && f.window->height() <= 400 && scroll->verticalScrollBar()->maximum() > 0,
                  "short screen can scroll through the pet cards");
            if (scroll) {
                scroll->ensureWidgetVisible(f.confirm);
                check(scroll->viewport()->rect().contains(f.confirm->mapTo(scroll->viewport(), QPoint(0, 0))) &&
                          scroll->viewport()->rect().contains(f.confirm->mapTo(scroll->viewport(), f.confirm->rect().bottomRight())),
                      "adoption confirmation is fully reachable");
            }
            f.window->close();
        }) && opened, "closing cancels");
        check(store.read("pet").isEmpty(), "cancel leaves no adoption record");
    }
    {
        Store store(dir.path());
        check(openWith(store, [&](Form f) {
            check(f.name->text().isEmpty(), "cancelled draft discarded on relaunch");
            f.chestnut->click();
            f.calf->click();
            check(f.calf->isChecked() && !f.chestnut->isChecked(), "one pet selected");
            for (const auto &bad : {QString(), QStringLiteral("　 "), QString(17, QChar(u'马'))}) {
                f.name->setText(bad);
                check(!f.confirm->isEnabled(), "invalid name rejected");
            }
            f.name->setText(QStringLiteral("🐎").repeated(16));
            check(f.confirm->isEnabled(), "sixteen supplementary characters accepted");
            f.name->setText("  " + nickname + "  ");
            check(store.read("pet").isEmpty(), "draft remains uncommitted");
            if (qEnvironmentVariableIsSet("DESKPET_ADOPTION_CAPTURE"))
                check(f.window->grab().save(qEnvironmentVariable("DESKPET_ADOPTION_CAPTURE")),
                      "adoption screenshot saved");
            f.confirm->click();
        }), "confirm succeeds");
    }
    {
        Store store(dir.path());
        check(openWith(store, [&](Form) { check(false, "unexpected adoption prompt after restart"); }),
              "restart accepts saved pet");
        Yard yard(store, true);
        check(yard.pet().isVisible() && yard.pet().species() == "calf" &&
                  yard.pet().title().contains(nickname), "adopted pet appears with matching identity");
        yard.feed();
        const auto pet = store.read("pet");
        check(pet["species"] == "calf" && pet["coat"] == "piebald" && pet["name"] == nickname && pet["meal"].toInteger() > 0,
              "trimmed name survives routine preference saves");
    }
    {
        Store store(dir.path());
        const QJsonObject legacy{{"coat", "mist"}, {"introduced", true}, {"quiet", true},
                                 {"meal", 123}, {"home", QJsonObject{{"dx", 72}}}};
        const QJsonObject reminder{{"text", "Meeting"}, {"next", 1900000000}};
        check(store.write("pet", legacy) && store.write("reminder", reminder), "legacy fixture");
        check(!openWith(store, [&](Form f) {
            check(f.chestnut->isChecked(), "legacy pony preselected");
            f.window->reject();
        }) && store.read("pet") == legacy, "cancel preserves legacy preferences");
        check(openWith(store, [&](Form f) {
            f.name->setText(nickname);
            QSqlQuery sql(QSqlDatabase::database(QSqlDatabase::connectionNames().first()));
            check(sql.exec("CREATE TRIGGER stop_write BEFORE INSERT ON state "
                           "BEGIN SELECT RAISE(ABORT, 'test write failure'); END"), "install failure");
            f.confirm->click();
            check(f.window->isVisible() && f.name->text() == nickname && store.read("pet") == legacy,
                  "failed save retains editable form and existing pet");
            check(sql.exec("DROP TRIGGER stop_write"), "remove failure");
            f.confirm->click();
        }), "retry succeeds");
        auto expected = legacy;
        expected["species"] = "pony";
        expected["name"] = nickname;
        expected["coat"] = "chestnut";
        check(store.read("pet") == expected && store.read("reminder") == reminder,
              "migration retains all settings and reminder");
        auto namedMist = expected;
        namedMist["coat"] = "mist";
        check(store.write("pet", namedMist), "seed previously adopted grey pony");
        check(openWith(store, [&](Form) { check(false, "unnecessary re-adoption"); }) &&
                  store.read("pet") == expected && store.read("reminder") == reminder,
              "named grey pony migrates automatically");
        auto oldDog = expected;
        oldDog["species"] = "dog";
        expected = oldDog;
        expected["coat"] = "village";
        for (const auto *coat : {"husky", "corgi"}) {
            oldDog["coat"] = coat;
            check(store.write("pet", oldDog) &&
              openWith(store, [&](Form) { check(false, "dog should keep its profile"); }) &&
              store.read("pet") == expected && store.read("reminder") == reminder,
              "previous dog upgrades without changing its home, name or reminders");
        }
    }
    {
        QTemporaryDir firstRun;
        Store store(firstRun.path());
        check(openWith(store, [](Form f) {
            f.window->findChild<QPushButton *>("page2")->click();
            f.window->findChild<QCheckBox *>("allowVisits")->click();
            f.window->findChild<QPushButton *>("page0")->click();
            auto *dragon = f.window->findChild<QToolButton *>("dragon");
            auto *snake = f.window->findChild<QToolButton *>("snake");
            if (!dragon || !snake)
                qFatal("Missing reptile adoption cards");
            dragon->click();
            snake->click();
            f.name->setText(QStringLiteral("小橘"));
            f.confirm->click();
        }) && store.read("pet")["species"] == "snake" && store.read("pet")["visitsAllowed"] == false, "first adoption can opt out before joining LAN");
    }
    for (const auto &species : {QStringLiteral("mouse"), QStringLiteral("rooster"),
                                QStringLiteral("rabbit"), QStringLiteral("pig")}) {
        QTemporaryDir fresh;
        if (!fresh.isValid())
            return 1;
        Store store(fresh.path());
        check(openWith(store, [&](Form f) {
            auto *card = f.window->findChild<QToolButton *>(species);
            auto *scroll = f.window->findChild<QScrollArea *>("profileScroll");
            if (!scroll || !card || card->icon().pixmap(card->iconSize()).isNull())
                qFatal("Missing adoption controls or pet portrait");
            auto reveal = [scroll](QWidget *control) {
                scroll->ensureWidgetVisible(control);
                QApplication::processEvents();
                if (control->visibleRegion().isEmpty())
                    qFatal("Unreachable adoption control: %s", qPrintable(control->objectName()));
            };
            reveal(card);
            card->click();
            reveal(f.name);
            f.name->setText(QStringLiteral("豆豆"));
            reveal(f.confirm);
            f.confirm->click();
        }) && store.read("pet")["species"] == species, "new companion adopted");
    }
    return errors ? 1 : 0;
}
