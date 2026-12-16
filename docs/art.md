# 宠物模型、动画与尺寸

| 宠物 | 离线建模源 | 动作特征 |
|---|---|---|
| 栗棕小马 | `tools/bake_pony.py` | 马鬃、长尾与马蹄，走跑、低头嚼胡萝卜、抬蹄提醒。 |
| 花斑小牛 | `tools/bake_calf.py` | 黑白花斑、短角、宽耳、粉鼻与分趾蹄。待机甩尾动耳，走跑、低头吃三叶草、抬头提醒。 |
| 中华田园犬 | `tools/bake_companion.py dog` | 黄褐短毛、深色口鼻、棕眼和上卷的长尾；奔跑时伸舌，投喂狗饼干。 |
| 橘纹小猫 | `tools/bake_companion.py cat` | 额纹、胡须、绿眼与翘尾；待机眨眼摆尾，投喂小鱼干。 |
| 青玉小龙 | `tools/bake_reptiles.py dragon` | 金色分叉龙角、长须和背鳍，蜿蜒腾跃，投喂朱果。 |
| 玉米小蛇 | `tools/bake_reptiles.py snake` | 橙红鞍斑、浅色腹鳞，贴地游动、吐信，投喂鸟蛋。 |
| 灰绒小鼠 | `tools/bake_mouse.py` | 圆耳、长须和卷尾，嗅探、捧食葵花籽。 |
| 金羽公鸡 | `tools/bake_rooster.py` | 红冠、金色颈羽、青绿长尾，低头啄玉米粒，提醒时展翅。 |
| 奶油小兔 | `tools/bake_farm.py rabbit` | 长耳、绒球尾，蹦跳、啃胡萝卜，提醒时抬起前爪。 |
| 粉桃小猪 | `tools/bake_farm.py pig` | 圆鼻盘、卷尾和小蹄子，拱鼻嗅探，投喂苹果。 |

十个模型按各自的关节和步态离线渲染。共用摄影棚和图集工具 `tools/pet_art.py`。`assets/animations.json` 约定每帧 288 × 256 像素、8 列、五组共 52 个有效帧。每个物种独立输出透明图集与领养肖像。

桌面默认逻辑窗口为 135 × 120。调整尺寸时，Qt 按物种、帧和显示尺寸更新点击轮廓。领养卡片使用独立肖像，跟桌面尺寸分别显示。

## 重新出图

在安装 Blender `bpy`（验证版本为 5.3）和 Pillow 的 Python 环境中，从项目根目录执行所需的脚本。普通构建或运行应用直接使用内置资源。

```sh
python tools/bake_pony.py
python tools/bake_calf.py
python tools/bake_companion.py dog
python tools/bake_companion.py cat
python tools/bake_reptiles.py dragon
python tools/bake_reptiles.py snake
python tools/bake_mouse.py
python tools/bake_rooster.py
python tools/bake_farm.py rabbit
python tools/bake_farm.py pig
```

追加 `--sample` 可只渲染一个姿态，通过 `PET_PREVIEW` 设置输出路径。小马脚本同时生成应用图标。
