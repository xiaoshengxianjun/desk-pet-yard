#pragma once
#include "petwindow.h"
#include "petmenu.h"
#include "store.h"
#include "visit.h"
#include <QMenu>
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
    void checkReminder();
    void completeReminder(bool snooze);
    bool due() const { return m_pending; }

  private:
    Yard(Store &store, const QJsonObject &prefs, bool testing);
    bool suspended() const { return m_pauses.toInt() != 0; }
    bool canVisit() const;
    void buildMenu();
    void openPetMenu(QPoint position);
    void positionGuest();
    void setHidden(bool hidden);
    void setQuiet(bool quiet);
    void showBubble(const QString &message, bool buttons = false);
    void editReminder();
    void invite();
    void travel();
    void savePrefs();
    Store &m_store;
    QString m_name;
    PetWindow m_pet;
    std::unique_ptr<PetWindow> m_guest;
    Visit m_visit;
    QMenu m_menu;
    std::unique_ptr<PetMenu> m_popup, m_guestPopup;
    QSystemTrayIcon m_tray;
    QDialog m_bubble;
    QLabel *m_message = nullptr;
    QPushButton *m_done = nullptr, *m_later = nullptr;
    QAction *m_feed = nullptr;
    QAction *m_show = nullptr, *m_tripEnd = nullptr, *m_quietItem = nullptr;
    QTimer m_clock, m_bubbleTimer;
    bool m_hidden = false, m_quiet = false, m_away = false;
    QFlags<PauseSource> m_pauses;
    bool m_pending = false, m_testing;
    qint64 m_lastMeal = 0;
};
