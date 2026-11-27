#include "petwindow.h"
#include <QApplication>
#include <QCache>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QMouseEvent>
#include <QQmlContext>
#include <QRandomGenerator>
#include <QScreen>
#include <QSurfaceFormat>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_MACOS
void configurePetPanel(QWindow *window);
#endif

namespace {
constexpr QSize originalSize(180, 160);
// Logical pixels per second, shared by the menu actions and both phases of roaming.
constexpr double runSpeed = 98.0;
constexpr double walkSpeed = 43.0;
constexpr int frenzyMultiplier = 2;
}

PetWindow::Atlas PetWindow::loadAtlas(const QString &assetBase, QSize target) {
    Atlas data;
    QFile file(":/assets/animations.json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto config = QJsonDocument::fromJson(file.readAll()).object();
    data.columns = config["columns"].toInt();
    data.rows = config["rows"].toInt();
    const int w = config["width"].toInt(), h = config["height"].toInt();
    const QImage atlas(assetBase + ".png");
    if (data.columns < 1 || data.rows < 1 || w < 1 || h < 1 || atlas.size() != QSize(w * data.columns, h * data.rows))
        return {};
    const auto clips = config["actions"].toObject();
    for (auto it = clips.begin(); it != clips.end(); ++it) {
        const auto c = it.value().toObject();
        data.clips.insert(it.key(), {c["first"].toInt(), c["count"].toInt(), c["fps"].toInt()});
    }
    // Match the displayed species and logical size, including the reflected silhouette.
    for (int i = 0; i < data.rows * data.columns; ++i) {
        const auto tile = atlas.copy(i % data.columns * w, i / data.columns * h, w, h)
                              .scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_ARGB32);
        QRegion normal, mirrored;
        for (int y = 0; y < target.height(); ++y) {
            const auto pixels = reinterpret_cast<const QRgb *>(tile.constScanLine(y));
            int start = -1;
            for (int x = 0; x <= target.width(); ++x) {
                const bool solid = x < target.width() && qAlpha(pixels[x]) > 8;
                if (solid && start < 0)
                    start = x;
                if (!solid && start >= 0) {
                    normal += QRect(start, y, x - start, 1);
                    mirrored += QRect(target.width() - x, y, x - start, 1);
                    start = -1;
                }
            }
        }
        data.masks.append(normal);
        data.mirrors.append(mirrored);
    }
    return data;
}

PetWindow::PetWindow(const QString &species, int scale, bool visitor) : m_visitor(visitor) {
    setTitle(visitor ? QStringLiteral("来访的宠物") : QStringLiteral("桌角小院"));
    setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus |
             Qt::NoDropShadowWindowHint);
    QSurfaceFormat surface = format();
    surface.setAlphaBufferSize(8);
    setFormat(surface);
    setColor(Qt::transparent);
    setResizeMode(SizeRootObjectToView);
    setAppearance(species, scale);
    if (m_masks.isEmpty())
        return;
    rootContext()->setContextProperty("petWindow", this);
    setSource(QUrl("qrc:/qt/qml/DeskPet/qml/Pet.qml"));
    m_idle.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &PetWindow::advance);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        const int pick = QRandomGenerator::global()->bounded(10);
        play(pick < 6 ? "idle" : pick < 9 ? "walk" : "jog");
    });
    for (auto *s : QGuiApplication::screens())
        observeScreen(s);
    connect(qApp, &QGuiApplication::screenAdded, this, &PetWindow::observeScreen);
    connect(qApp, &QGuiApplication::screenRemoved, this,
            [this] { QTimer::singleShot(0, this, [this] {
                if (isTravelling())
                    rest();
                setPosition(anchor());
            }); });
}

void PetWindow::observeScreen(QScreen *s) {
    connect(s, &QScreen::availableGeometryChanged, this, [this, s] {
        if (isTravelling() && screen() == s)
            rest();
        if (!m_drag && !isTravelling())
            setPosition(anchor());
    });
}

QPoint PetWindow::bounded(QPoint p, QScreen *s) const {
    if (!s)
        return p;
    const QRect a = s->availableGeometry();
    return {std::clamp(p.x(), a.left(), std::max(a.left(), a.x() + a.width() - width())),
            std::clamp(p.y(), a.top(), std::max(a.top(), a.y() + a.height() - height()))};
}

QPoint PetWindow::anchor() const {
    QScreen *target = QGuiApplication::primaryScreen();
    for (auto *s : QGuiApplication::screens())
        if (s->name() == m_screenName) {
            target = s;
            break;
        }
    if (!target)
        return {};
    const QRect a = target->availableGeometry();
    return bounded({a.x() + a.width() - width() - m_inset.x(), a.y() + a.height() - height() - m_inset.y()},
                   target);
}

QJsonObject PetWindow::home() const {
    return {{"screen", m_screenName}, {"dx", m_inset.x()}, {"dy", m_inset.y()}};
}

void PetWindow::restoreHome(const QJsonObject &location) {
    m_screenName = location["screen"].toString();
    m_inset = {location["dx"].toInt(22), location["dy"].toInt(12)};
    setPosition(anchor());
}

void PetWindow::display(int frame) {
    m_tile = frame;
    if (!m_masks.isEmpty())
        setMask(m_left ? m_mirrors.at(frame) : m_masks.at(frame));
    emit frameChanged();
}

void PetWindow::setLeft(bool left) {
    if (left == m_left)
        return;
    m_left = left;
    emit facingChanged();
}

QUrl PetWindow::atlasSource() const {
    return QUrl("qrc" + petType(m_species).assetBase() + ".png");
}

void PetWindow::setAppearance(const QString &species, int scale) {
    const auto &type = petType(species);
    if (std::find(petScales.begin(), petScales.end(), scale) == petScales.end())
        scale = defaultPetScale;
    if (m_species == type.species && m_scale == scale)
        return;
    const QSize target = originalSize * (scale / 100.0);
    const QString key = type.species + QString::number(scale);
    // Keep at most two recently used sets; each active window shares its Qt containers.
    static QCache<QString, Atlas> cache(2);
    if (!cache.contains(key))
        cache.insert(key, new Atlas(loadAtlas(type.assetBase(), target)));
    const auto &data = *cache.object(key);
    m_columns = data.columns;
    m_rows = data.rows;
    m_clips = data.clips;
    m_masks = data.masks;
    m_mirrors = data.mirrors;
    m_species = type.species;
    m_scale = scale;
    const QPoint bottomRight = position() + QPoint(width(), height());
    setMinimumSize(QSize(1, 1));
    setMaximumSize(target);
    resize(target);
    setMinimumSize(target);
    setPosition(isVisible() ? bounded(bottomRight - QPoint(width(), height()), screen()) : anchor());
    rest();
    emit appearanceChanged();
}

void PetWindow::setQuiet(bool quiet) {
    m_quiet = quiet;
    rest();
}

void PetWindow::showPet() {
    setPosition(anchor());
    show();
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() == "cocoa")
        configurePetPanel(this);
#endif
    setPosition(anchor()); // The native window may be repositioned when first shown.
    rest();
}

void PetWindow::hidePet() {
    m_tick.stop();
    m_idle.stop();
    m_pressed = m_drag = m_grabbedRoaming = false;
    hide();
    if (isTravelling())
        rest();
}

void PetWindow::scheduleIdle() {
    if (isVisible() && !m_quiet && !m_pressed)
        m_idle.start(6500 + QRandomGenerator::global()->bounded(9500));
}

void PetWindow::rest() {
    m_tick.stop();
    m_idle.stop();
    if (isRoaming())
        setPosition(anchor());
    m_action = "idle";
    display(0);
    scheduleIdle();
}

void PetWindow::play(const QString &action) {
    if (!isVisible())
        return;
    if (action == "frenzy" || action == "run") {
        startTravel(action);
        return;
    }
    const auto clip = m_clips.constFind(action == "jog" ? QStringLiteral("run") : action);
    if (clip == m_clips.cend())
        return;
    const bool localMovement = action == "walk" || action == "jog";
    if (isRoaming() && !localMovement)
        setPosition(anchor());
    m_idle.stop();
    m_action = action;
    m_loops = localMovement ? 3 : 1;
    if (localMovement) {
        m_x = x();
        setLeft(x() >= anchor().x() - 55);
    }
    display(clip->first);
    m_motion.start();
    m_tick.setTimerType(Qt::CoarseTimer);
    m_tick.start(1000 / clip->fps);
}

void PetWindow::startTravel(const QString &action) {
    if (!screen() || !m_clips.contains("run") || !m_clips.contains("walk"))
        return;
    m_idle.stop();
    m_action = action;
    m_travelPosition = position();
    if (action == "run") {
        m_runStart = position();
        const QRect area = screen()->availableGeometry();
        const int left = area.left();
        const int right = std::max(left, area.right() + 1 - width());
        const int edge = x() - left > right - x() ? left : right;
        m_destination = QPoint(edge, m_runStart.y());
        if (m_destination == m_runStart) {
            rest();
            return;
        }
    } else {
        const QRect area = screen()->availableGeometry();
        m_frenzyRoute = FrenzyRoute(QRect(area.topLeft(), bounded(area.bottomRight(), screen())));
        m_destination = m_frenzyRoute.targetFor(m_travelPosition, 0, *QRandomGenerator::global());
    }
    m_lastTravelStep = 0;
    m_motion.start();
    const auto run = m_clips.value("run");
    if (m_destination.x() != x())
        setLeft(m_destination.x() < x());
    display(run.first);
    m_tick.setTimerType(Qt::PreciseTimer);
    const int fps = run.fps * (action == "frenzy" ? frenzyMultiplier : 1);
    m_tick.start(1000 / fps);
}

void PetWindow::advanceTravel() {
    const qint64 elapsed = m_motion.elapsed();
    const bool returning = m_action == "returnHome";
    const bool frenzy = m_action == "frenzy";
    if (frenzy && elapsed >= frenzyDurationSeconds * 1000) {
        // Walking starts at the visible endpoint when the running time expires.
        m_action = "returnHome";
        m_travelPosition = position();
        m_destination = anchor();
        m_motion.restart();
        m_lastTravelStep = 0;
        const auto walk = m_clips.value("walk");
        if (m_destination.x() != x())
            setLeft(m_destination.x() < x());
        display(walk.first);
        m_tick.start(1000 / walk.fps);
        return;
    }

    const QPointF delta = QPointF(m_destination) - m_travelPosition;
    const double remaining = std::hypot(delta.x(), delta.y());
    const qint64 stepMs = std::min<qint64>(elapsed - m_lastTravelStep, 120);
    m_lastTravelStep = elapsed;
    const int multiplier = frenzy ? frenzyMultiplier : 1;
    const double step = (returning ? walkSpeed : runSpeed * multiplier) * stepMs / 1000.0;
    const bool arrived = remaining <= step;
    m_travelPosition = arrived ? QPointF(m_destination) : m_travelPosition + delta * (step / remaining);
    const bool previousFacing = m_left;
    if (delta.x() != 0)
        setLeft(delta.x() < 0);
    setPosition(m_travelPosition.toPoint());
    if (frenzy) {
        m_destination = m_frenzyRoute.targetFor(m_travelPosition, elapsed, *QRandomGenerator::global());
    } else if (arrived) {
        if (m_action == "run" && m_destination != m_runStart) {
            m_destination = m_runStart;
            setLeft(m_runStart.x() < x());
        } else {
            rest();
            return;
        }
    }
    const auto clip = m_clips.value(returning ? "walk" : "run");
    const int frame = clip.first + int(elapsed * clip.fps * multiplier / 1000) % clip.count;
    if (frame != m_tile || previousFacing != m_left)
        display(frame);
}

void PetWindow::advance() {
    if (isTravelling()) {
        advanceTravel();
        return;
    }
    const auto clip = m_clips.value(m_action == "jog" ? QStringLiteral("run") : m_action);
    if (m_action == "walk" || m_action == "jog") {
        const double distance =
            std::min<qint64>(120, m_motion.restart()) * (m_action == "walk" ? walkSpeed : runSpeed) / 1000.0;
        const QPoint base = anchor();
        const int lo = bounded(base - QPoint(150, 0), screen()).x();
        const int hi = bounded(base + QPoint(75, 0), screen()).x();
        if (m_x <= lo)
            setLeft(false);
        if (m_x >= hi)
            setLeft(true);
        // An interrupted long run can start this walk outside the normal range.
        m_x = std::clamp(m_x + (m_left ? -distance : distance),
                         std::min(m_x, double(lo)), std::max(m_x, double(hi)));
        setX(qRound(m_x));
    }
    int next = m_tile + 1;
    if (next >= clip.first + clip.count) {
        if (--m_loops <= 0) {
            rest();
            return;
        }
        next = clip.first;
    }
    display(next);
}

void PetWindow::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::RightButton) {
        emit menuRequested(e->globalPosition().toPoint());
    } else if (e->button() == Qt::LeftButton) {
        m_pressed = true;
        m_drag = false;
        m_press = e->globalPosition().toPoint();
        m_pressWindow = position();
        m_grabbedRoaming = isRoaming();
        if (m_grabbedRoaming)
            m_action = "idle"; // Keep the grabbed position as the start of a possible drag.
        rest();
    }
    e->accept();
}
void PetWindow::mouseDoubleClickEvent(QMouseEvent *e) { mousePressEvent(e); }

void PetWindow::mouseMoveEvent(QMouseEvent *e) {
    if (!m_pressed || m_visitor)
        return;
    const QPoint point = e->globalPosition().toPoint();
    if (!m_drag && (point - m_press).manhattanLength() < QApplication::startDragDistance())
        return;
    m_drag = true;
    setPosition(bounded(m_pressWindow + point - m_press, QGuiApplication::screenAt(point)));
}

void PetWindow::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || !m_pressed)
        return;
    m_pressed = false;
    if (m_drag) {
        auto *s = QGuiApplication::screenAt(position() + QPoint(width() / 2, height() / 2));
        if (!s)
            s = screen();
        if (s) {
            const QRect a = s->availableGeometry();
            m_screenName = s->name();
            m_inset = {a.x() + a.width() - width() - x(), a.y() + a.height() - height() - y()};
            emit homeChanged();
        }
    } else {
        if (m_grabbedRoaming)
            setPosition(anchor());
        emit feedRequested();
    }
    m_drag = m_grabbedRoaming = false;
    if (!m_tick.isActive())
        scheduleIdle();
}
