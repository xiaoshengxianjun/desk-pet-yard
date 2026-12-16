#include "home.h"
#include "pettype.h"
#include "reminders.h"
#include "store.h"
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDateTime>
#include <QHeaderView>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#ifdef Q_OS_MACOS
void focusYardWindow();
#endif

namespace {
QLabel *label(const QString &text, const char *role) {
    auto *widget = new QLabel(text);
    widget->setObjectName(role);
    widget->setTextFormat(Qt::PlainText);
    widget->setWordWrap(true);
    return widget;
}

QVBoxLayout *pageLayout(QWidget *page, const QString &title, const QString &caption) {
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 24, 26, 22);
    layout->setSpacing(10);
    layout->addWidget(label(title, "heading"));
    layout->addWidget(label(caption, "muted"));
    layout->addSpacing(6);
    return layout;
}

class NavigationButton final : public QPushButton {
  public:
    explicit NavigationButton(const QString &text) : QPushButton(text) {
        setProperty("nav", true);
        setAutoDefault(false);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_MacShowFocusRect, false);
    }
  protected:
    void paintEvent(QPaintEvent *event) override {
        QPushButton::paintEvent(event);
        if (hasFocus() && !isDown() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            QPainter painter(this);
            painter.setPen(isChecked() ? QColor("#365f46") : QColor("#c2d3c4"));
            painter.drawLine(13, height() - 5, width() - 14, height() - 5);
        }
    }
};

class Switch final : public QCheckBox {
  public:
    Switch() {
        setAttribute(Qt::WA_MacShowFocusRect, false);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(54, 40);
    }
  protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF rail(5, (height() - 22) / 2., 44, 22);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? QColor("#37654a") : QColor("#74786f"));
        p.drawRoundedRect(rail, 11, 11);
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(rail.left() + (isChecked() ? 24 : 3), rail.top() + 3, 16, 16));
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#37654a"), 1.5, Qt::SolidLine));
            p.drawRoundedRect(rail.adjusted(-3,-3,3,3), 13, 13);
        }
    }
};
}

Home::Home(Store &store, bool adopting)
    : QDialog(nullptr, Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint),
      m_store(store), m_adopting(adopting) {
    setObjectName(adopting ? "adoption" : "management");
    if (adopting)
        setWindowModality(Qt::ApplicationModal);
    setWindowTitle(QStringLiteral("桌角小宠 · 桌面宠物管理"));
    setStyleSheet(QStringLiteral(R"(
        QDialog { background: #faf9f4; color: #253b30; }
        QLabel { color: #263e30; background: transparent; }
        QLabel#heading { font-size: 25px; font-weight: bold; }
        QLabel#brand { color: #fffdf2; font-size: 21px; font-weight: bold; }
        QLabel#railCaption { color: #c2d3c4; font-size: 12px; }
        QLabel#muted, QLabel#hint, QLabel#visitStatus, QLabel#emptyTasks { color: #526354; }
        QLabel#field { font-size: 14px; font-weight: bold; }
        QWidget#rail { background: #243e31; }
        QFrame#visitCard { background: #edf2e8; border: 1px solid #cbd8c6; border-radius: 10px; }
        QPushButton { color: #314738; background: #fffdf7; border: 1px solid #a6b2a1;
                      border-radius: 6px; padding: 7px 13px; }
        QPushButton:hover { background: #e8eee3; }
        QPushButton:disabled { background: #e6e7de; color: #666d63; border-color: #d9ddd2; }
        QPushButton[primary="true"]:enabled { background: #365f46; color: white; border-color: #365f46; font-weight: bold; }
        QPushButton[primary="true"]:hover:enabled { background: #284d37; }
        QPushButton:focus, QToolButton[petCard="true"]:focus { border: 2px solid #b97c3d; }
        QPushButton[nav="true"] { background: transparent; color: #e7eee4; text-align: left;
                                  padding: 9px 12px; border: 1px solid transparent; }
        QPushButton[nav="true"]:hover { background: #345440; }
        QPushButton[nav="true"]:checked { background: #e3efdc; color: #213d2d; font-weight: bold; }
        QPushButton[nav="true"]:focus, QPushButton[nav="true"]:pressed { border: 1px solid transparent; outline: none; }
        QPushButton[nav="true"]:disabled { color: #a7baab; }
        QToolButton[petCard="true"] { background: #fffcf5; color: #493a2a; border: 2px solid #dddccc;
                      border-radius: 10px; font-weight: bold; padding: 5px; }
        QToolButton[petCard="true"]:hover { background: #f4f0e4; border-color: #a4af98; }
        QToolButton[petCard="true"]:checked { background: #e9f1e2; border-color: #567d58; }
        QToolButton[petCard="true"]:checked:focus { border-color: #ab7134; }
        QLineEdit, QDateTimeEdit, QComboBox, QTreeWidget { background: #fffefa; color: #263a2e;
                      border: 1px solid #adb8a9; border-radius: 6px; padding: 6px;
                      selection-background-color: #d6e5cf; selection-color: #233c2c; }
        QLineEdit:focus, QDateTimeEdit:focus, QTreeWidget:focus { border-color: #456b50; }
        QTreeWidget::item { padding: 6px 2px; }
        QTreeWidget::item:selected { background: #dcead6; color: #233c2c; }
        QHeaderView::section { background: #eef2e9; color: #485b49; border: 0; padding: 6px; }
    )"));
    auto *shell = new QHBoxLayout(this);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);
    auto *rail = new QWidget;
    rail->setObjectName("rail");
    rail->setAttribute(Qt::WA_StyledBackground);
    rail->setFixedWidth(146);
    auto *nav = new QVBoxLayout(rail);
    nav->setContentsMargins(15, 27, 15, 19);
    nav->setSpacing(6);
    nav->addWidget(label(QStringLiteral("桌角小宠"), "brand"));
    nav->addWidget(label(QStringLiteral("桌面宠物管理"), "railCaption"));
    nav->addSpacing(22);
    m_pages = new QStackedWidget;
    auto *profile = new QScrollArea;
    profile->setObjectName("profileScroll");
    profile->setFrameShape(QFrame::NoFrame);
    profile->setWidgetResizable(true);
    profile->setWidget(profilePage());
    profile->widget()->setAutoFillBackground(false);
    profile->viewport()->setAutoFillBackground(false);
    m_pages->addWidget(profile);
    m_pages->addWidget(tasksPage());
    m_pages->addWidget(visitsPage());
    auto *navigation = new QButtonGroup(this);
    const QStringList titles{QStringLiteral("我的宠物"), QStringLiteral("定时提醒"), QStringLiteral("串门设置")};
    for (int i = 0; i < titles.size(); ++i) {
        auto *button = new NavigationButton(titles[i]);
        button->setObjectName(QStringLiteral("page%1").arg(i));
        button->setCheckable(true);
        button->setChecked(i == 0);
        if (adopting && i == 1) {
            button->setEnabled(false);
            button->setToolTip(QStringLiteral("领养宠物后即可设置提醒"));
        }
        navigation->addButton(button, i);
        nav->addWidget(button);
    }
    connect(navigation, &QButtonGroup::idClicked, m_pages, &QStackedWidget::setCurrentIndex);
    connect(m_pages, &QStackedWidget::currentChanged, this, [this](int index) {
        if (index == 1)
            refreshTasks();
    });
    nav->addStretch();
    if (!adopting) {
        auto *quit = new NavigationButton(QStringLiteral("退出桌角小宠"));
        connect(quit, &QPushButton::clicked, qApp, &QCoreApplication::quit);
        nav->addWidget(quit);
    }
    shell->addWidget(rail);
    shell->addWidget(m_pages, 1);
    resize(qMin(830, screen()->availableGeometry().width() - 40), qMin(520, screen()->availableGeometry().height() - 60));
    validate();
    refreshTasks();
}

void Home::present() {
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() == "cocoa")
        focusYardWindow();
#endif
    showNormal();
    raise();
    activateWindow();
}

QWidget *Home::profilePage() {
    auto *page = new QWidget;
    auto *layout = pageLayout(page, m_adopting ? QStringLiteral("领养一只宠物") : QStringLiteral("我的宠物"),
                              m_adopting ? QStringLiteral("选一位伙伴，给它起个名字，再带回桌角。")
                                         : QStringLiteral("更换伙伴或名字后，已有提醒和住处都会保留。"));
    const auto pet = m_store.read("pet");
    m_savedName = pet["name"].toString();
    m_savedSpecies = pet["species"].toString();
    auto *cards = new QGridLayout;
    cards->setSpacing(12);
    m_choices = new QButtonGroup(this);
    for (const auto &type : petTypes()) {
        auto *card = new QToolButton;
        card->setProperty("petCard", true);
        card->setObjectName(type.species);
        card->setAccessibleName(type.label);
        card->setText(type.label);
        card->setIcon(QIcon(type.assetBase() + "-portrait.png"));
        card->setIconSize({90, 80});
        card->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        card->setFocusPolicy(Qt::StrongFocus);
        card->setCheckable(true);
        m_choices->addButton(card);
        const int slot = cards->count();
        cards->addWidget(card, slot / 5, slot % 5);
        connect(card, &QToolButton::toggled, card, [card, title = type.label](bool on) {
            card->setText(on ? QStringLiteral("✓  ") + title : title);
        });
        card->setChecked(type.species == m_savedSpecies ||
                         (m_savedSpecies.isEmpty() && pet.contains("coat") && type.species == "pony"));
    }
    layout->addLayout(cards);
    layout->addSpacing(3);
    auto *field = label(QStringLiteral("宠物名字"), "field");
    layout->addWidget(field);
    m_name = new QLineEdit(m_savedName);
    m_name->setObjectName("petName");
    m_name->setAccessibleName(field->text());
    m_name->setPlaceholderText(QStringLiteral("例如：栗子"));
    field->setBuddy(m_name);
    layout->addWidget(m_name);
    m_hint = label({}, "hint");
    layout->addWidget(m_hint);
    layout->addStretch();
    m_save = new QPushButton(m_adopting ? QStringLiteral("确认领养，带回桌角") : QStringLiteral("保存更改"));
    m_save->setObjectName("confirm");
    m_save->setProperty("primary", true);
    layout->addWidget(m_save, 0, Qt::AlignRight);
    connect(m_choices, &QButtonGroup::buttonToggled, this, &Home::validate);
    connect(m_name, &QLineEdit::textChanged, this, &Home::validate);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const auto &type = petType(m_choices->checkedButton()->objectName());
        const auto name = m_name->text().trimmed();
        auto pet = m_store.read("pet");
        pet["species"] = type.species;
        pet["coat"] = type.coat;
        pet["name"] = name;
        if (m_adopting && (!m_allow->isChecked() || pet.contains("visitsAllowed")))
            pet["visitsAllowed"] = m_allow->isChecked();
        if (!m_store.write("pet", pet)) {
            m_hint->setText(QStringLiteral("保存失败，请检查磁盘空间或写入权限后重试。"));
            return;
        }
        m_savedName = name;
        m_savedSpecies = type.species;
        m_name->setText(name);
        validate();
        m_hint->setText(QStringLiteral("已保存，桌面上的宠物已更新。"));
        emit profileSaved(name, type.species);
        if (m_adopting)
            accept();
    });
    return page;
}

void Home::validate() {
    auto *choice = m_choices->checkedButton();
    const auto name = m_name->text().trimmed();
    const bool valid = validPetName(name);
    m_hint->setText(!valid && !m_name->text().isEmpty() ? QStringLiteral("请输入 1 至 16 个可见字符。")
                    : valid && !choice ? QStringLiteral("请选择上方的一只宠物。")
                                       : QStringLiteral("名字可包含 1 至 16 个字或表情。"));
    m_name->setAccessibleDescription(m_hint->text());
    m_save->setEnabled(valid && choice && (m_adopting || name != m_savedName ||
                                           choice->objectName() != m_savedSpecies));
}

void Home::selectSpecies(const QString &species) {
    auto *checked = m_choices->checkedButton();
    const bool follow = checked && checked->objectName() == m_savedSpecies;
    m_savedSpecies = species;
    if (follow)
        findChild<QToolButton *>(species)->setChecked(true);
    validate();
}

QWidget *Home::tasksPage() {
    auto *page = new QWidget;
    auto *layout = pageLayout(page, QStringLiteral("定时提醒"), QStringLiteral("到点时由宠物提醒你，每条提醒可单独设置气泡显示时长。"));
    m_empty = label(QStringLiteral("还没有提醒\n点击「新建提醒」安排第一件事。"), "emptyTasks");
    m_empty->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_empty, 1);
    m_tasks = new QTreeWidget;
    m_tasks->setObjectName("taskList");
    m_tasks->setAccessibleName(QStringLiteral("提醒计划"));
    m_tasks->setHeaderLabels({QStringLiteral("提醒内容"), QStringLiteral("下次时间"), QStringLiteral("重复")});
    m_tasks->setRootIsDecorated(false);
    m_tasks->header()->setStretchLastSection(false);
    m_tasks->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int column : {1, 2})
        m_tasks->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    layout->addWidget(m_tasks, 1);
    auto *row = new QHBoxLayout;
    auto *create = new QPushButton(QStringLiteral("新建提醒"));
    create->setObjectName("addTask");
    create->setProperty("primary", true);
    auto *edit = new QPushButton(QStringLiteral("编辑"));
    auto *remove = new QPushButton(QStringLiteral("删除"));
    edit->setObjectName("editTask");
    remove->setObjectName("deleteTask");
    edit->setEnabled(false);
    remove->setEnabled(false);
    for (auto *button : {edit, remove, create})
        button->setAutoDefault(false);
    row->addWidget(edit);
    row->addWidget(remove);
    row->addStretch();
    row->addWidget(create);
    layout->addLayout(row);
    connect(create, &QPushButton::clicked, this, [this] { editTask(true); });
    connect(edit, &QPushButton::clicked, this, [this] { editTask(false); });
    connect(remove, &QPushButton::clicked, this, &Home::deleteTask);
    connect(m_tasks, &QTreeWidget::itemDoubleClicked, this, [this] { editTask(false); });
    connect(m_tasks, &QTreeWidget::itemSelectionChanged, this, [this, edit, remove] {
        const bool selected = !m_tasks->selectedItems().isEmpty();
        edit->setEnabled(selected);
        remove->setEnabled(selected);
    });
    return page;
}

void Home::refreshTasks() {
    const auto selected = m_tasks->currentItem() ? m_tasks->currentItem()->data(0, Qt::UserRole).toString() : QString();
    m_tasks->clear();
    for (const auto &r : Reminders::list(m_store)) {
        const auto when = QDateTime::fromSecsSinceEpoch(r["next"].toInteger());
        auto display = when.toString("yyyy-MM-dd HH:mm");
        if (when <= QDateTime::currentDateTime())
            display = QStringLiteral("待处理");
        auto *item = new QTreeWidgetItem(m_tasks, {r["text"].toString(), display, Reminders::repeatLabel(r["repeat"].toInt())});
        item->setData(0, Qt::UserRole, r["id"].toString());
        item->setToolTip(0, r["text"].toString());
        if (selected == r["id"].toString())
            m_tasks->setCurrentItem(item);
    }
    m_tasks->setVisible(m_tasks->topLevelItemCount() != 0);
    m_empty->setVisible(m_tasks->topLevelItemCount() == 0);
}

void Home::newReminder() {
    findChild<QPushButton *>("page1")->click();
    editTask(true);
}

void Home::editTask(bool create) {
    QJsonObject existing;
    if (!create) {
        if (!m_tasks->currentItem())
            return;
        const auto id = m_tasks->currentItem()->data(0, Qt::UserRole).toString();
        for (const auto &r : Reminders::list(m_store))
            if (r["id"] == id)
                existing = r;
        if (existing.isEmpty())
            return;
    }
    if (Reminders::edit(this, m_store, existing)) {
        refreshTasks();
        emit tasksChanged();
    }
}

void Home::deleteTask() {
    auto *item = m_tasks->currentItem();
    if (!item)
        return;
    const auto id = item->data(0, Qt::UserRole).toString();
    QMessageBox confirm(QMessageBox::Question, QStringLiteral("删除提醒"),
                        QStringLiteral("删除「%1」？").arg(item->text(0)), QMessageBox::NoButton, this);
    confirm.setTextFormat(Qt::PlainText);
    auto *remove = confirm.addButton(QStringLiteral("删除"), QMessageBox::DestructiveRole);
    confirm.setDefaultButton(confirm.addButton(QStringLiteral("取消"), QMessageBox::RejectRole));
    confirm.exec();
    if (confirm.clickedButton() == remove) {
        if (Reminders::replace(m_store, id, {}))
            emit tasksChanged();
        else
            QMessageBox::information(this, QStringLiteral("未能删除"), QStringLiteral("请检查提醒是否仍存在及磁盘是否可写。"));
        refreshTasks();
    }
}

QWidget *Home::visitsPage() {
    auto *page = new QWidget;
    auto *layout = pageLayout(page, QStringLiteral("串门设置"), QStringLiteral("决定你的宠物能否与同一局域网内的伙伴见面。"));
    auto *card = new QFrame;
    card->setObjectName("visitCard");
    auto *row = new QHBoxLayout(card);
    row->setContentsMargins(15, 15, 15, 15);
    auto *labels = new QVBoxLayout;
    labels->addWidget(label(QStringLiteral("允许宠物串门"), "field"));
    m_visitStatus = label({}, "visitStatus");
    labels->addWidget(m_visitStatus);
    row->addLayout(labels, 1);
    m_allow = new Switch;
    m_allow->setObjectName("allowVisits");
    m_allow->setAccessibleName(QStringLiteral("允许宠物串门"));
    m_allow->setFocusPolicy(Qt::StrongFocus);
    m_allow->setChecked(m_store.read("pet")["visitsAllowed"].toBool(true));
    row->addWidget(m_allow);
    layout->addWidget(card);
    layout->addWidget(label(QStringLiteral("双方开启串门并允许本地网络通信后，宠物偶尔会去做客，约半分钟后回家。安静模式会暂停串门，关闭开关会立即结束拜访。"), "muted"));
    layout->addStretch();
    auto status = [this] {
        m_visitStatus->setText(m_allow->isChecked() ? QStringLiteral("已开启 · 可以出门，也接待来客")
                                                     : QStringLiteral("已关闭 · 宠物留在本机，谢绝来客"));
    };
    status();
    connect(m_allow, &QCheckBox::toggled, this, [this, status](bool enabled) {
        if (!m_adopting) {
            auto pet = m_store.read("pet");
            pet["visitsAllowed"] = enabled;
            if (!m_store.write("pet", pet)) {
                QSignalBlocker block(m_allow);
                m_allow->setChecked(!enabled);
                m_visitStatus->setText(QStringLiteral("保存失败，开关已恢复。"));
                return;
            }
            emit visitsChanged(enabled);
        }
        status();
    });
    return page;
}
