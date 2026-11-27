#include "petmenu.h"
#include "pettype.h"
#include "petwindow.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidgetAction>

namespace {
void addCommands(QMenu &destination, const QMenu &source) {
    for (auto *action : source.actions()) {
        if (auto *submenu = action->menu()) {
            addCommands(*destination.addMenu(submenu->title()), *submenu);
        } else if (action->isSeparator()) {
            if (action->text().isEmpty())
                destination.addSeparator();
        } else {
            destination.addAction(action);
        }
    }
}
QString menuStyle(bool dark) {
    return QStringLiteral(R"(
        QMenu { background: %1; color: %2; border: 1px solid %3; border-radius: 10px;
                padding: 5px; }
        QMenu::item { min-height: 20px; padding: 4px 24px 4px 18px; border-radius: 5px; }
        QMenu::item:selected { color: %4; background: %5; }
        QMenu::item:disabled { color: %6; }
        QMenu::right-arrow { width: 7px; height: 10px; margin-right: 4px; }
        QMenu::separator { height: 1px; background: %3; margin: 4px 8px; }
        QWidget#petHeader { background: %7; border-radius: 7px; }
        QLabel#petName { color: %2; font-weight: bold; }
        QLabel#petDetail { color: %8; }
        QLabel#portrait { background: %9; border-radius: 7px; }
    )").arg(dark ? "#292e29" : "#fffcf5", dark ? "#f2f1e7" : "#2b332c",
            dark ? "#495046" : "#dedfcf", dark ? "#f7fff2" : "#193d29",
            dark ? "#3e6049" : "#dcebdc", dark ? "#a6aaa0" : "#746f67",
            dark ? "#363e34" : "#edf0e5", dark ? "#c7ccbf" : "#52624f",
            dark ? "#494e40" : "#e0e5d4");
}
} // namespace

PetMenu::PetMenu() {
    setObjectName("petMenu");
    setAccessibleName(QStringLiteral("宠物操作"));
    setMinimumWidth(204);
    setAttribute(Qt::WA_TranslucentBackground);
    auto *header = new QWidget;
    header->setObjectName("petHeader");
    header->setAttribute(Qt::WA_StyledBackground);
    // The popup is already in the usable screen area, including on Macs with a notch.
    header->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    auto *row = new QHBoxLayout(header);
    row->setContentsMargins(9, 7, 12, 7);
    row->setSpacing(10);
    m_portrait = new QLabel;
    m_portrait->setObjectName("portrait");
    m_portrait->setFixedSize(42, 40);
    m_portrait->setAlignment(Qt::AlignCenter);
    row->addWidget(m_portrait);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(1);
    m_name = new QLabel;
    m_name->setObjectName("petName");
    m_name->setTextFormat(Qt::PlainText);
    auto font = m_name->font();
    font.setBold(true);
    m_name->setFont(font);
    m_detail = new QLabel;
    m_detail->setObjectName("petDetail");
    auto detailFont = m_detail->font();
    if (detailFont.pointSizeF() > 10)
        detailFont.setPointSizeF(detailFont.pointSizeF() - 1);
    m_detail->setFont(detailFont);
    labels->addWidget(m_name);
    labels->addWidget(m_detail);
    row->addLayout(labels, 1);
    auto *identity = new QWidgetAction(this);
    identity->setDefaultWidget(header);
    identity->setEnabled(false);
    addAction(identity);
    header->setEnabled(true); // Keep the portrait in full color on this non-selectable row.
}

PetMenu::PetMenu(QMenu &commands) : PetMenu() {
    addCommands(*this, commands);
}

PetMenu::PetMenu(PetWindow &guest, QAction &endVisit) : PetMenu() {
    setObjectName("guestMenu");
    const auto food = petType(guest.species()).food;
    addAction(QStringLiteral("喂%1").arg(food), &guest, [&guest] { guest.play("eat"); });
    addAction(&endVisit);
    connect(&guest, &PetWindow::menuRequested, this, [this, &guest](QPoint position) {
        openAt(position, QStringLiteral("来访的宠物"), guest.species(), guest.scalePercent());
    });
}

void PetMenu::openAt(QPoint position, const QString &name, const QString &species, int scale) {
    const auto &type = petType(species);
    const QString css = menuStyle(qApp->palette().color(QPalette::Window).lightness() < 128);
    if (css != styleSheet())
        setStyleSheet(css);
    m_portrait->setPixmap(QIcon(type.assetBase() + "-portrait.png").pixmap(QSize(40, 36), devicePixelRatioF()));
    m_name->setText(m_name->fontMetrics().elidedText(name, Qt::ElideRight, 155));
    m_name->setToolTip(name);
    m_detail->setText(QStringLiteral("%1 · %2%").arg(type.label).arg(scale));
    popup(position);
}
