#pragma once
#include <QDialog>

class QButtonGroup;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTreeWidget;
class Store;

class Home final : public QDialog {
    Q_OBJECT
  public:
    Home(Store &store, bool adopting);
    void present();
    void selectSpecies(const QString &species);
    void refreshTasks();
    void newReminder();
  signals:
    void profileSaved(const QString &name, const QString &species);
    void visitsChanged(bool enabled);
    void tasksChanged();
  private:
    QWidget *profilePage();
    QWidget *tasksPage();
    QWidget *visitsPage();
    void validate();
    void editTask(bool create);
    void deleteTask();
    Store &m_store;
    const bool m_adopting;
    QStackedWidget *m_pages;
    QButtonGroup *m_choices;
    QCheckBox *m_allow;
    QLabel *m_hint, *m_visitStatus, *m_empty;
    QLineEdit *m_name;
    QPushButton *m_save;
    QTreeWidget *m_tasks;
    QString m_savedName, m_savedSpecies;
};

bool validPetName(const QString &name);
