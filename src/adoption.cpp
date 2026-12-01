#include "adoption.h"
#include "home.h"
#include "store.h"
#include "pettype.h"
#include <QRegularExpression>
#include <QTextBoundaryFinder>

constexpr int maxNameLength = 16;

bool validPetName(const QString &name) {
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

static bool hasProfile(const QJsonObject &pet) {
    const auto &type = petType(pet["species"].toString());
    return pet["species"] == type.species && pet["coat"] == type.coat &&
           validPetName(pet["name"].toString().trimmed());
}

bool ensurePetAdopted(Store &store, bool *newlyAdopted) {
    if (newlyAdopted)
        *newlyAdopted = false;
    const auto pet = store.read("pet");
    if (hasProfile(pet))
        return true;
    if (pet["species"] == "pony" && pet["coat"] == "mist" && validPetName(pet["name"].toString().trimmed())) {
        auto updated = pet;
        updated["coat"] = petType("pony").coat;
        if (store.write("pet", updated))
            return true;
    }
    Home home(store, true);
    home.present();
    const bool accepted = home.exec() == QDialog::Accepted;
    if (newlyAdopted)
        *newlyAdopted = accepted;
    return accepted;
}
