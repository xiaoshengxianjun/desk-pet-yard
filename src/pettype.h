#pragma once
#include <QString>
#include <array>

struct PetType {
    QString species, coat, label, food;
    QString assetBase() const { return ":/assets/" + species + "/" + coat; }
};

const std::array<PetType, 10> &petTypes();
const PetType &petType(const QString &species);

const PetType *petForCoat(const QByteArray &coat);

inline constexpr std::array<int, 4> petScales{60, 75, 100, 125};
inline constexpr int defaultPetScale = 75;
