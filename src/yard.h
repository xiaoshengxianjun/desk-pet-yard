#pragma once
#include "petwindow.h"
#include "home.h"
#include "neighborhood.h"
#include "petmenu.h"
#include "store.h"
#include "visit.h"
#include <QMenu>
#include <QHash>
#include <QSystemTrayIcon>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <memory>

class Yard final : public QObject {
    Q_OBJECT
  public:
    Yard(Store &store, bool testing = false);
    ~Yard();
    bool ready() const { return m_pet.valid(); }
    PetWindow &pet() { return m_pet; }
    enum class PauseSource { Power = 1, Screen = 2, Session = 4 };
    void setSuspended(bool suspended, PauseSource source = PauseSource::Power);
    void feed();
    void openManagement();
    void checkReminder();
    void completeReminder();
    bool due() const { return m_pending; }

  signals:
    void trayReminderDue(QString text);

  private:
    void checkTrayReminders(const QList<QJsonObject> &tasks, qint64 now);
    Yard(Store &store, const QJsonObject &prefs, bool testing);
    bool suspended() const { return m_pauses.toInt() != 0; }
    void updateVisits();
    void applyProfile(const QString &name, const QString &species);
    void buildMenu();
    void openPetMenu(QPoint position);
    void positionGuest();
    void setHidden(bool hidden);
    void setQuiet(bool quiet);
    void showBubble(const QString &message, bool buttons = false);
    void savePrefs();
    Store &m_store;
    QString m_name;
    PetWindow m_pet;
    std::unique_ptr<PetWindow> m_guest;
    Visit m_visit;
    Neighborhood m_neighborhood{m_visit};
    std::unique_ptr<Home> m_home;
    bool m_visitsAllowed = true;
    int m_bubbleSeconds = 60;
    QHash<QString, qint64> m_trayOccurrences;
    QString m_pendingId, m_pendingText;
    QMenu m_menu;
    std::unique_ptr<PetMenu> m_popup, m_guestPopup;
    QSystemTrayIcon m_tray;
    QDialog m_bubble;
    QLabel *m_message = nullptr;
    QPushButton *m_done = nullptr;
    QAction *m_show = nullptr, *m_identity = nullptr, *m_quietItem = nullptr;
    QTimer m_clock, m_bubbleTimer;
    bool m_hidden = false, m_quiet = false, m_away = false;
    QFlags<PauseSource> m_pauses;
    bool m_pending = false, m_testing;
    qint64 m_lastMeal = 0, m_nextAlert = 0;
};
