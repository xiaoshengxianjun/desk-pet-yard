#include "reminders.h"
#include "store.h"
#include <QButtonGroup>
#include <QCalendarWidget>
#include <QToolButton>
#include <QTimer>
#include <QVariantAnimation>
#include <QTableView>
#include <QMouseEvent>
#include <QTextCharFormat>
#include <QPainter>
#include <QGraphicsEffect>
#include <QCheckBox>
#include <QComboBox>
#include <QListView>
#include <QScreen>
#include <QStyleFactory>
#include <array>
#include <QGridLayout>
#include <QRadioButton>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QVBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QUuid>
#include <algorithm>

QList<QJsonObject> Reminders::list(const Store &store) {
    const auto record = store.read("reminder");
    QList<QJsonObject> tasks;
    if (record.contains("next")) {
        auto legacy = record;
        legacy["id"] = "legacy";
        tasks.append(legacy);
    } else {
        const auto items = record["items"].toArray();
        for (const auto &item : items)
            tasks.append(item.toObject());
    }
    std::stable_sort(tasks.begin(), tasks.end(), [](const auto &a, const auto &b) {
        return a["next"].toInteger() < b["next"].toInteger();
    });
    return tasks;
}

bool Reminders::replace(Store &store, const QString &id, const QJsonObject &task) {
    auto tasks = list(store);
    auto found = std::find_if(tasks.begin(), tasks.end(), [&](const auto &r) { return r["id"] == id; });
    if (id.isEmpty() && !task.isEmpty()) {
        auto added = task;
        added["id"] = QUuid::createUuid().toString(QUuid::WithoutBraces);
        tasks.append(added);
    } else if (found == tasks.end()) {
        return false;
    } else if (task.isEmpty()) {
        tasks.erase(found);
    } else {
        *found = task;
        (*found)["id"] = id;
    }
    QJsonArray items;
    for (const auto &r : tasks)
        items.append(r);
    return store.write("reminder", items.isEmpty() ? QJsonObject{} : QJsonObject{{"items", items}});
}

namespace {
constexpr std::array<int, 5> durations{30, 60, 120, 300, 600};
}

int Reminders::bubbleSeconds(const QJsonObject &task) {
    const int seconds = task["bubbleSeconds"].toInt(60);
    return std::find(durations.begin(), durations.end(), seconds) != durations.end() ? seconds : 60;
}

int Reminders::intervalSeconds(int repeat) {
    if (repeat == 3)
        return 1800;
    if (repeat == 4)
        return 3600;
    return 0;
}

QString Reminders::repeatLabel(int repeat) {
    if (repeat == 3)
        return QStringLiteral("每半小时");
    if (repeat == 4)
        return QStringLiteral("每小时");
    if (repeat == 1)
        return QStringLiteral("每天");
    if (repeat == 2)
        return QStringLiteral("工作日");
    return QStringLiteral("仅一次");
}

namespace {
// Round the composited popup once, including the calendar header and viewport.
class PopupSurface final : public QGraphicsEffect {
  protected:
    void draw(QPainter *painter) override {
        QPoint origin;
        const auto pixels = sourcePixmap(Qt::LogicalCoordinates, &origin, NoPad);
        const QRectF bounds(QPointF(0, 0), pixels.deviceIndependentSize());
        painter->save();
        painter->translate(origin);
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QBrush(pixels));
        painter->drawRoundedRect(bounds, 6, 6);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QColor("#adb8a9"));
        painter->drawRoundedRect(bounds.adjusted(.5, .5, -.5, -.5), 5.5, 5.5);
        painter->restore();
    }
};

void stylePopup(QWidget *window) {
    window->setWindowFlags(window->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    window->setAttribute(Qt::WA_TranslucentBackground);
    if (auto *frame = qobject_cast<QFrame *>(window))
        frame->setFrameShape(QFrame::NoFrame);
    window->setGraphicsEffect(new PopupSurface);
}

class DurationCombo final : public QComboBox {
  public:
    explicit DurationCombo(QWidget *parent) : QComboBox(parent) {
        // Keep keyboard navigation and dismissal in Qt's list popup on both platforms.
        auto *popupStyle = QStyleFactory::create("Fusion");
        popupStyle->setParent(this);
        setStyle(popupStyle);
        auto *list = new QListView(this);
        list->setMouseTracking(true);
        list->setStyle(popupStyle);
        setView(list);
        stylePopup(list->window());
        list->setStyleSheet(QStringLiteral(R"(
            QListView { background: #fffefa; color: #294532; border: none;
                        padding: 4px; outline: 0; }
            QListView::item { padding: 6px 10px; border-radius: 4px; }
            QListView::item:hover { background: #e7efe3; color: #294532; }
            QListView::item:selected { background: #d3e3ce; color: #213d2a; }
        )"));
    }

    void showPopup() override {
        QComboBox::showPopup();
        auto *popup = view()->window();
        const auto area = screen()->availableGeometry();
        const auto top = mapToGlobal(QPoint(0, 0));
        const int w = std::min(width(), area.width());
        const int x = std::clamp(top.x(), area.left(), area.right() + 1 - w);
        int y = top.y() + height();
        if (y + popup->height() > area.bottom() + 1)
            y = std::max(area.top(), top.y() - popup->height());
        popup->setGeometry(x, y, w, popup->height());
    }
};

class ReminderCalendar final : public QCalendarWidget {
  public:
    ReminderCalendar() {
        setNavigationBarVisible(false);
        auto *bar = new QWidget(this);
        bar->setObjectName("calendarHeader");
        bar->setAttribute(Qt::WA_StyledBackground);
        auto *row = new QHBoxLayout(bar);
        row->setContentsMargins(4, 2, 4, 2);
        auto *previous = new QToolButton(bar);
        auto *next = new QToolButton(bar);
        previous->setObjectName("previousMonth");
        previous->setAccessibleName(QStringLiteral("上个月"));
        next->setAccessibleName(QStringLiteral("下个月"));
        previous->setIcon(QIcon(":/assets/ui/chevron-left.png"));
        next->setIcon(QIcon(":/assets/ui/chevron-right.png"));
        auto *heading = new QLabel(bar);
        heading->setAlignment(Qt::AlignCenter);
        row->addWidget(previous);
        row->addWidget(heading, 1);
        row->addWidget(next);
        static_cast<QVBoxLayout *>(layout())->insertWidget(0, bar);
        auto updateHeader = [this, previous, next, heading] {
            const QDate first(yearShown(), monthShown(), 1);
            heading->setText(first.toString(QStringLiteral("yyyy 年 M 月")));
            previous->setEnabled(first > minimumDate());
            next->setEnabled(first.addMonths(1) <= maximumDate());
        };
        connect(this, &QCalendarWidget::currentPageChanged, this, updateHeader);
        connect(previous, &QToolButton::clicked, this, &QCalendarWidget::showPreviousMonth);
        connect(next, &QToolButton::clicked, this, &QCalendarWidget::showNextMonth);
        connect(this, &QCalendarWidget::selectionChanged, this, updateHeader);
        updateHeader();
        view = findChild<QTableView *>();
        view->viewport()->setMouseTracking(true);
        view->viewport()->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (view && watched == view->viewport() &&
            (event->type() == QEvent::MouseMove || event->type() == QEvent::Leave)) {
            const QModelIndex next = event->type() == QEvent::MouseMove
                ? view->indexAt(static_cast<QMouseEvent *>(event)->position().toPoint()) : QModelIndex{};
            if (hovered != next) {
                const QRect previous = view->visualRect(hovered);
                hovered = next;
                view->viewport()->update(previous.united(view->visualRect(next)));
            }
        }
        return QCalendarWidget::eventFilter(watched, event);
    }

    void paintCell(QPainter *painter, const QRect &rect, QDate date) const override {
        const bool available = date >= minimumDate() && date <= maximumDate();
        const bool selected = available && date == selectedDate();
        const bool over = hovered.isValid() && view->visualRect(hovered).contains(rect.center()) &&
                          !selected && available;
        if (available && !over && !selected && date.month() == monthShown()) {
            QCalendarWidget::paintCell(painter, rect, date);
            return;
        }
        painter->save();
        if (selected || over) {
            painter->fillRect(rect, QColor("#fffefa"));
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? QColor("#365f46") : QColor("#e0ebdc"));
            painter->drawRoundedRect(rect.adjusted(1, 1, -1, -1), 4, 4);
        }
        painter->setPen(selected ? Qt::white : !available ? QColor("#a4a99f")
                            : over ? QColor("#294532") : QColor("#72796e"));
        painter->drawText(rect, Qt::AlignCenter, locale().toString(date.day()));
        painter->restore();
    }
  private:
    QTableView *view = nullptr;
    QModelIndex hovered;
};

class ReminderTimeField final : public QDateTimeEdit {
  public:
    ReminderTimeField(const QDateTime &value, QWidget *parent) : QDateTimeEdit(value, parent) {
        turn.setDuration(160);
        turn.setStartValue(0.);
        turn.setEndValue(180.);
        turn.setEasingCurve(QEasingCurve::InOutCubic);
        connect(&turn, &QVariantAnimation::valueChanged, this, [this] { update(); });
    }

    void watchCalendar() {
        stylePopup(calendarWidget()->window());
        calendarWidget()->window()->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if ((event->type() == QEvent::Show || event->type() == QEvent::Hide) &&
            calendarWidget() && watched == calendarWidget()->window()) {
            turn.setDirection(event->type() == QEvent::Show ? QAbstractAnimation::Forward
                                                           : QAbstractAnimation::Backward);
            if (turn.state() != QAbstractAnimation::Running)
                turn.start();
        }
        return QDateTimeEdit::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent *event) override {
        QDateTimeEdit::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(width() - 20., height() / 2.);
        painter.rotate(turn.currentValue().toReal());
        painter.setPen(QPen(QColor("#345841"), 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolyline(QPolygonF{{-5., -2.5}, {0., 2.5}, {5., -2.5}});
    }

    void resizeEvent(QResizeEvent *event) override {
        QDateTimeEdit::resizeEvent(event);
        if (auto *calendar = calendarWidget()) {
            auto *popup = calendar->window();
            const auto margins = popup->contentsMargins() + popup->layout()->contentsMargins();
            calendar->setFixedWidth(width() - margins.left() - margins.right());
            popup->setFixedWidth(width());
        }
    }
  private:
    QVariantAnimation turn;
};

QTimer *styleCalendar(ReminderTimeField &field) {
    field.setCalendarPopup(true);
    field.setStyleSheet(QStringLiteral(R"(
        QDateTimeEdit { background: #fffefa; color: #263a2e; border: 1px solid #adb8a9;
                        border-radius: 6px; padding: 6px 34px 6px 9px; }
        QDateTimeEdit:focus { border-color: #456b50; }
        QDateTimeEdit::drop-down { subcontrol-origin: padding; subcontrol-position: right center;
                                   width: 30px; margin-right: 4px; border: none; background: transparent; }
        QDateTimeEdit::down-arrow { image: none; width: 0; height: 0; }
    )"));
    field.setMinimumDate(QDate::currentDate());
    auto *calendar = new ReminderCalendar;
    field.setCalendarWidget(calendar);
    field.watchCalendar();
    calendar->setLocale(QLocale(QLocale::Chinese, QLocale::China));
    calendar->setFirstDayOfWeek(Qt::Monday);
    calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    calendar->setMinimumSize(308, 246);
    // A reminder editor can remain open overnight.
    auto *dayBoundary = new QTimer(&field);
    dayBoundary->setTimerType(Qt::PreciseTimer);
    auto refreshRange = [&field, calendar, dayBoundary] {
        const auto now = QDateTime::currentDateTime();
        field.setMinimumDate(now.date());
        auto *previous = calendar->findChild<QToolButton *>("previousMonth");
        previous->setEnabled(QDate(calendar->yearShown(), calendar->monthShown(), 1) > now.date());
        dayBoundary->start(int(now.msecsTo(now.date().addDays(1).startOfDay())) + 1);
    };
    QObject::connect(dayBoundary, &QTimer::timeout, &field, refreshRange);
    refreshRange();
    QTextCharFormat header;
    header.setForeground(QColor("#536957"));
    header.setBackground(QColor("#edf2e9"));
    calendar->setHeaderTextFormat(header);
    QTextCharFormat weekend;
    weekend.setForeground(QColor("#6b6658"));
    calendar->setWeekdayTextFormat(Qt::Saturday, weekend);
    calendar->setWeekdayTextFormat(Qt::Sunday, weekend);
    calendar->setStyleSheet(QStringLiteral(R"(
        QCalendarWidget { background: #fffefa; }
        QWidget#calendarHeader { background: #e8efe4; }
        QCalendarWidget QToolButton { background: transparent; color: #294532; border: none;
                                      padding: 4px 8px; min-height: 26px; border-radius: 4px; }
        QCalendarWidget QToolButton:hover, QCalendarWidget QToolButton:focus { background: #d6e4d1; }
        QCalendarWidget QToolButton::menu-indicator { image: none; width: 0px; }
        QToolButton#qt_calendar_prevmonth { qproperty-icon: url(:/assets/ui/chevron-left.png); }
        QToolButton#qt_calendar_nextmonth { qproperty-icon: url(:/assets/ui/chevron-right.png); }
        QCalendarWidget QAbstractItemView { background: #fffefa; alternate-background-color: #edf2e9;
            color: #2f4435; selection-background-color: #365f46; selection-color: white; border: 0; }
        QCalendarWidget QMenu, QCalendarWidget QSpinBox { background: #fffefa; color: #294532; }
    )"));
    return dayBoundary;
}
}

bool Reminders::edit(QWidget *parent, Store &store, const QJsonObject &existing) {
    QDialog dialog(parent);
    dialog.setObjectName("taskEditor");
    dialog.setWindowTitle(existing.isEmpty() ? QStringLiteral("新建提醒") : QStringLiteral("编辑提醒"));
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    form->setContentsMargins(24, 22, 24, 22);
    form->setSpacing(14);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    dialog.setMinimumWidth(420);
    QLineEdit text(existing["text"].toString(), &dialog);
    text.setMaxLength(80);
    text.setPlaceholderText(QStringLiteral("例如：起来走走"));
    auto next = QDateTime::fromSecsSinceEpoch(existing["next"].toInteger());
    if (next <= QDateTime::currentDateTime())
        next = QDateTime::currentDateTime().addSecs(300);
    ReminderTimeField when(next, &dialog);
    when.setDisplayFormat("yyyy-MM-dd HH:mm");
    auto *dayBoundary = styleCalendar(when);
    const int saved = existing["repeat"].toInt();
    QCheckBox repeating(QStringLiteral("重复提醒"), &dialog);
    // Use one style for indicator and label geometry; Cocoa tool indicators
    // otherwise retain their native vertical inset inside the taller form rows.
    auto *optionStyle = QStyleFactory::create("Fusion");
    optionStyle->setParent(&dialog);
    repeating.setStyle(optionStyle);
    const int optionHeight = std::max(28, repeating.sizeHint().height());
    repeating.setAttribute(Qt::WA_LayoutUsesWidgetRect);
    repeating.setFixedHeight(optionHeight);
    repeating.setChecked(saved != 0);
    QWidget frequencies(&dialog);
    QGridLayout grid(&frequencies);
    grid.setVerticalSpacing(14);
    grid.setContentsMargins(0, 0, 0, 0);
    QButtonGroup choices(&dialog);
    int position = 0;
    for (int mode : {3, 4, 1, 2}) {
        auto *option = new QRadioButton(repeatLabel(mode), &frequencies);
        option->setStyle(optionStyle);
        option->setAttribute(Qt::WA_LayoutUsesWidgetRect);
        option->setFixedHeight(optionHeight);
        choices.addButton(option, mode);
        grid.addWidget(option, position / 2, position % 2);
        ++position;
    }
    choices.button(saved >= 1 && saved <= 4 ? saved : 3)->setChecked(true);
    form->addRow(QStringLiteral("提醒内容"), &text);
    form->addRow(QStringLiteral("下次时间"), &when);
    DurationCombo duration(&dialog);
    duration.setObjectName("bubbleDuration");
    for (const int seconds : durations)
        duration.addItem(seconds < 60 ? QStringLiteral("%1 秒").arg(seconds)
                                      : QStringLiteral("%1 分钟").arg(seconds / 60), seconds);
    duration.setCurrentIndex(duration.findData(bubbleSeconds(existing)));
    form->addRow(QStringLiteral("气泡时长"), &duration);
    auto addOptionRow = [&](const QString &title, QWidget *field, QWidget *buddy) {
        auto *label = new QLabel(title, &dialog);
        label->setFixedHeight(optionHeight);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setBuddy(buddy);
        form->addRow(label, field);
        form->setAlignment(label, Qt::AlignTop);
    };
    addOptionRow(QStringLiteral("提醒方式"), &repeating, &repeating);
    addOptionRow(QStringLiteral("重复频率"), &frequencies, choices.button(3));
    form->setRowVisible(&frequencies, repeating.isChecked());
    QObject::connect(&repeating, &QCheckBox::toggled, &dialog, [&](bool on) {
        form->setRowVisible(&frequencies, on);
        dialog.resize(dialog.width(), dialog.sizeHint().height());
    });
    QLabel hint(&dialog);
    hint.setObjectName("taskHint");
    auto repeatMode = [&] { return repeating.isChecked() ? choices.checkedId() : 0; };
    auto firstOccurrence = [&] {
        auto first = when.dateTime();
        first.setTime(QTime(first.time().hour(), first.time().minute()));
        if (repeatMode() == 2)
            while (first.date().dayOfWeek() > 5)
                first = first.addDays(1);
        return first;
    };
    auto updateHint = [&] {
        const int mode = repeatMode();
        const auto first = firstOccurrence();
        const auto days = QDate::currentDate().daysTo(first.date());
        const auto day = days == 0 ? QStringLiteral("今天") : days == 1 ? QStringLiteral("明天")
                       : QStringLiteral("%1 天后").arg(days);
        hint.setText(QStringLiteral("%1（%2）%3 提醒，%4。")
                         .arg(first.date().toString("yyyy-MM-dd"), day, first.time().toString("HH:mm"),
                              mode ? repeatLabel(mode) + QStringLiteral("重复") : repeatLabel(mode)));
    };
    QObject::connect(dayBoundary, &QTimer::timeout, &dialog, updateHint);
    QObject::connect(&when, &QDateTimeEdit::dateTimeChanged, &dialog, updateHint);
    QObject::connect(&repeating, &QCheckBox::toggled, &dialog, updateHint);
    QObject::connect(&choices, &QButtonGroup::idClicked, &dialog, updateHint);
    updateHint();
    dialog.setStyleSheet(QStringLiteral(R"(
        QCheckBox, QRadioButton { color: #263e30; spacing: 7px; }
        QComboBox#bubbleDuration { combobox-popup: 0; padding-right: 34px; }
        QComboBox#bubbleDuration::drop-down { subcontrol-origin: padding; subcontrol-position: right center;
                                             width: 30px; margin-right: 4px; border: none; }
        QComboBox#bubbleDuration::down-arrow { image: url(:/assets/ui/chevron-down.png); width: 14px; height: 14px; }
        QLabel#taskHint { color: #55685b; }
    )"));
    hint.setWordWrap(true);
    form->addRow(&hint);
    layout->addStretch(1);
    QFrame footer(&dialog);
    footer.setObjectName("taskFooter");
    auto *actions = new QHBoxLayout(&footer);
    actions->setContentsMargins(24, 12, 24, 12);
    actions->addStretch();
    QDialogButtonBox buttons(&footer);
    auto *save = buttons.addButton(QStringLiteral("设置提醒"), QDialogButtonBox::AcceptRole);
    save->setStyleSheet(QStringLiteral(R"(
        QPushButton { background: #345d43; color: white; border: 1px solid #345d43;
                                border-radius: 6px; padding: 8px 16px; font-weight: bold; }
        QPushButton:hover { background: #284a34; }
        QPushButton:focus { border-color: #bc863f; }
    )"));
    save->setDefault(true);
    buttons.addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        const auto date = firstOccurrence();
        if (text.text().trimmed().isEmpty() || date <= QDateTime::currentDateTime()) {
            hint.setText(QStringLiteral("请输入提醒内容，并选择未来时间。"));
            return;
        }
        const int mode = repeatMode();
        if (replace(store, existing["id"].toString(), {{"text", text.text().trimmed()},
                     {"next", date.toSecsSinceEpoch()}, {"repeat", mode}, {"bubbleSeconds", duration.currentData().toInt()},
                     {"time", date.time().toString("HH:mm")}}))
            dialog.accept();
        else
            hint.setText(QStringLiteral("未能保存，请检查任务是否仍存在及磁盘是否可写。"));
    });
    actions->addWidget(&buttons);
    layout->addWidget(&footer);
    dialog.resize(460, dialog.sizeHint().height());
    return dialog.exec() == QDialog::Accepted;
}
