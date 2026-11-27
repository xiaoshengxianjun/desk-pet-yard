#pragma once
#include <QMenu>

class QLabel;
class PetWindow;

// The pet popup shares commands with the tray, but owns its widget menu tree.
class PetMenu final : public QMenu {
  public:
    explicit PetMenu(QMenu &commands);
    PetMenu(PetWindow &guest, QAction &endVisit);
    void openAt(QPoint position, const QString &name, const QString &species, int scale);

  private:
    PetMenu();
    QLabel *m_portrait, *m_name, *m_detail;
};
