#include "adoption.h"
#include "store.h"
#include "pettype.h"
#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

#ifdef Q_OS_MACOS
void focusAdoptionWindow();
#endif

namespace {
constexpr int maxNameLength = 16;

bool validName(const QString &name) {
    // Count visible characters: a joined emoji or accented letter counts as one.
    static const QRegularExpression visible(QStringLiteral("[^\\p{Z}\\p{C}\\p{M}]"));
    if (!name.contains(visible))
        return false;
    QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, name);
    for (int count = 0; boundary.toNextBoundary() >= 0; ++count) {
        if (count == maxNameLength)
            return false;
    }
    return true;
}

bool hasProfile(const QJsonObject &pet) {
    const auto &type = petType(pet["species"].toString());
    return pet["species"] == type.species && pet["coat"] == type.coat &&
           validName(pet["name"].toString().trimmed());
}

int openAdoption(Store &store, QJsonObject pet) {
    QDialog window(nullptr, Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                                Qt::WindowCloseButtonHint);
    window.setWindowTitle(QStringLiteral("桌角小院 · 领养"));
    window.setObjectName("adoption");
    window.setMinimumWidth(382);
    window.setStyleSheet(QStringLiteral(R"(
        QDialog#adoption { background: #faf7f0; }
        QLabel { color: #302c24; background: transparent; }
        QLabel#title { font-size: 26px; font-weight: bold; }
        QLabel#caption, QLabel#hint { color: #5f584a; }
        QLabel#field { font-weight: bold; }
        QToolButton { color: #3a3228; background: #fffcf6; border: 2px solid #c5bdaf;
                      border-radius: 12px; padding: 6px; font-weight: bold; }
        QToolButton:hover { background: #f4eee0; }
        QToolButton:checked { background: #eaf1e3; border-color: #456c4d; }
        QToolButton:focus { border: 2px dashed #31563b; }
        QLineEdit { color: #302c24; background: #fffdf8; border: 1px solid #a39988;
                    border-radius: 7px; padding: 0 10px; selection-background-color: #375f42;
                    selection-color: white; }
        QLineEdit:focus { border: 2px solid #456c4d; padding: 0 9px; }
        QPushButton { background: #355842; color: white; border: 2px solid transparent;
                      border-radius: 8px; padding: 4px 16px; font-weight: bold; }
        QPushButton:hover { background: #294734; }
        QPushButton:pressed { background: #20392a; }
        QPushButton:focus { border: 2px dashed #fff6d9; }
        QPushButton:disabled { background: #deded3; color: #625f54; }
    )"));
    auto *page = new QVBoxLayout(&window);
    page->setContentsMargins(24, 22, 24, 22);
    page->setSpacing(8);
    auto *title = new QLabel(QStringLiteral("领养一只宠物"));
    title->setObjectName("title");
    page->addWidget(title);
    auto *caption = new QLabel(QStringLiteral("选一位喜欢的伙伴，给它起个名字。"));
    caption->setObjectName("caption");
    page->addWidget(caption);
    page->addSpacing(6);

    QButtonGroup choices(&window);
    auto *cards = new QHBoxLayout;
    cards->setSpacing(12);
    page->addLayout(cards);
    for (const auto &type : petTypes()) {
        auto *card = new QToolButton;
        const QString label = type.label;
        card->setObjectName(type.species);
        card->setAccessibleName(label);
        card->setText(label);
        card->setIcon(QIcon(type.assetBase() + "-portrait.png"));
        card->setIconSize(QSize(144, 128));
        card->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        card->setFocusPolicy(Qt::StrongFocus);
        card->setCheckable(true);
        choices.addButton(card);
        cards->addWidget(card);
        QObject::connect(card, &QToolButton::toggled, card, [card, label](bool checked) {
            card->setText(checked ? QStringLiteral("✓  ") + label : label);
        });
        card->setChecked(pet.value("species") == type.species ||
                         (!pet.contains("species") && pet.contains("coat") && type.species == "pony"));
    }

    page->addSpacing(8);
    auto *nameLabel = new QLabel(QStringLiteral("宠物名字"));
    nameLabel->setObjectName("field");
    page->addWidget(nameLabel);
    auto *name = new QLineEdit(pet["name"].toString());
    name->setObjectName("petName");
    name->setAccessibleName(nameLabel->text());
    nameLabel->setBuddy(name);
    name->setMinimumHeight(40);
    name->setPlaceholderText(QStringLiteral("例如：栗子"));
    page->addWidget(name);
    auto *hint = new QLabel;
    hint->setWordWrap(true);
    hint->setObjectName("hint");
    page->addWidget(hint);
    page->addSpacing(6);
    auto *confirm = new QPushButton(QStringLiteral("确认领养，带回桌角"));
    confirm->setObjectName("confirm");
    confirm->setMinimumHeight(44);
    confirm->setDefault(true);
    confirm->setFocusPolicy(Qt::StrongFocus);
    page->addWidget(confirm);

    auto validate = [&] {
        const bool ok = validName(name->text().trimmed());
        hint->setText(ok || name->text().isEmpty()
                          ? QStringLiteral("名字可以写 1 至 16 个字。")
                          : QStringLiteral("请输入 1 至 16 个可见字符作为名字。"));
        if (ok && !choices.checkedButton())
            hint->setText(QStringLiteral("请选择上方的一只宠物。"));
        name->setAccessibleDescription(hint->text());
        confirm->setEnabled(choices.checkedButton() && ok);
    };
    QObject::connect(&choices, &QButtonGroup::buttonToggled, &window, validate);
    QObject::connect(name, &QLineEdit::textChanged, &window, validate);
    QObject::connect(confirm, &QPushButton::clicked, &window, [&] {
        if (!choices.checkedButton() || !validName(name->text().trimmed()))
            return;
        const auto &type = petType(choices.checkedButton()->objectName());
        pet["species"] = type.species;
        pet["coat"] = type.coat;
        pet["name"] = name->text().trimmed();
        if (!store.write("pet", pet)) {
            hint->setText(QStringLiteral("保存失败。请检查磁盘空间或写入权限，再点确认重试。"));
            return;
        }
        window.accept();
    });
    validate();
    return window.exec();
}
} // namespace

bool ensurePetAdopted(Store &store) {
    const auto pet = store.read("pet");
    if (hasProfile(pet))
        return true;
    if (pet["species"] == "pony" && pet["coat"] == "mist" && validName(pet["name"].toString().trimmed())) {
        auto updated = pet;
        updated["coat"] = petType("pony").coat;
        if (store.write("pet", updated))
            return true;
    }
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() == "cocoa")
        focusAdoptionWindow();
#endif
    return openAdoption(store, pet) == QDialog::Accepted;
}
