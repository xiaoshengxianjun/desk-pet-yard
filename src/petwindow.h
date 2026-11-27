#pragma once
#include "frenzyroute.h"
#include "pettype.h"
#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QQuickView>
#include <QRegion>
#include <QTimer>

class PetWindow final : public QQuickView {
    Q_OBJECT
    Q_PROPERTY(int tile READ tile NOTIFY frameChanged)
    Q_PROPERTY(int columns READ columns CONSTANT)
    Q_PROPERTY(int rows READ rows CONSTANT)
    Q_PROPERTY(bool facingLeft READ facingLeft NOTIFY facingChanged)
    Q_PROPERTY(QUrl atlasSource READ atlasSource NOTIFY appearanceChanged)
  public:
    static constexpr int frenzyDurationSeconds = 10;
    PetWindow(const QString &species, int scale, bool visitor = false);
    int tile() const { return m_tile; }
    int columns() const { return m_columns; }
    int rows() const { return m_rows; }
    bool facingLeft() const { return m_left; }
    QString species() const { return m_species; }
    int scalePercent() const { return m_scale; }
    QUrl atlasSource() const;
    bool valid() const { return !m_masks.isEmpty() && status() == Ready; }
    QString action() const { return m_action; }
    void setAppearance(const QString &species, int scale);
    void setQuiet(bool quiet);
    void restoreHome(const QJsonObject &location);
    QJsonObject home() const;
    void play(const QString &action);
    void rest();
    void showPet();
    void hidePet();
  signals:
    void frameChanged();
    void appearanceChanged();
    void facingChanged();
    void feedRequested();
    void menuRequested(QPoint pos);
    void homeChanged();

  protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

  private:
    struct Clip {
        int first, count, fps;
    };
    struct Atlas {
        int columns = 1, rows = 1;
        QHash<QString, Clip> clips;
        QList<QRegion> masks, mirrors;
    };
    static Atlas loadAtlas(const QString &assetBase, QSize target);
    bool isRoaming() const { return m_action == "frenzy" || m_action == "returnHome"; }
    bool isTravelling() const { return m_action == "run" || isRoaming(); }
    void startTravel(const QString &action);
    void advanceTravel();
    void advance();
    void scheduleIdle();
    void display(int frame);
    void observeScreen(QScreen *screen);
    QPoint bounded(QPoint position, QScreen *screen) const;
    void setLeft(bool left);
    QPoint anchor() const;
    QHash<QString, Clip> m_clips;
    QList<QRegion> m_masks, m_mirrors;
    QTimer m_tick, m_idle;
    QElapsedTimer m_motion;
    QPointF m_travelPosition;
    FrenzyRoute m_frenzyRoute;
    QPoint m_destination, m_runStart;
    qint64 m_lastTravelStep = 0;
    int m_scale = 0;
    QString m_species, m_action = "idle", m_screenName;
    int m_tile = 0, m_columns = 1, m_rows = 1, m_loops = 0;
    QPoint m_inset{22, 12}, m_press, m_pressWindow;
    double m_x = 0;
    bool m_left = true, m_quiet = false, m_drag = false, m_pressed = false, m_grabbedRoaming = false, m_visitor;
};
