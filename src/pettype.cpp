#include "pettype.h"
const std::array<PetType, 2> &petTypes() {
    static const std::array<PetType, 2> pets = {{
        {"pony", "chestnut", QStringLiteral("栗棕小马"), QStringLiteral("胡萝卜")},
        {"calf", "piebald", QStringLiteral("花斑小牛"), QStringLiteral("三叶草")}
    }};
    return pets;
}
const PetType &petType(const QString &species) {
    for (const auto &type : petTypes())
        if (type.species == species)
            return type;
    return petTypes().front();
}
