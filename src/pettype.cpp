#include "pettype.h"
const std::array<PetType, 10> &petTypes() {
    static const std::array<PetType, 10> pets = {{
        {"pony", "chestnut", QStringLiteral("栗棕小马"), QStringLiteral("胡萝卜")},
        {"calf", "piebald", QStringLiteral("花斑小牛"), QStringLiteral("三叶草")},
        {"dog", "village", QStringLiteral("中华田园犬"), QStringLiteral("狗饼干")},
        {"cat", "tabby", QStringLiteral("橘纹小猫"), QStringLiteral("小鱼干")},
        {"dragon", "jade", QStringLiteral("青玉小龙"), QStringLiteral("朱果")},
        {"snake", "corn", QStringLiteral("玉米小蛇"), QStringLiteral("鸟蛋")},
        {"mouse", "pearl", QStringLiteral("灰绒小鼠"), QStringLiteral("葵花籽")},
        {"rooster", "copper", QStringLiteral("金羽公鸡"), QStringLiteral("玉米粒")},
        {"rabbit", "cream", QStringLiteral("奶油小兔"), QStringLiteral("胡萝卜")},
        {"pig", "rose", QStringLiteral("粉桃小猪"), QStringLiteral("苹果")}
    }};
    return pets;
}
const PetType &petType(const QString &species) {
    for (const auto &type : petTypes())
        if (type.species == species)
            return type;
    return petTypes().front();
}


const PetType *petForCoat(const QByteArray &coat) {
    if (coat == "husky" || coat == "corgi")
        return &petType("dog");
    if (coat == "mist")
        return &petType("pony");
    for (const auto &type : petTypes())
        if (type.coat.toLatin1() == coat)
            return &type;
    return nullptr;
}
