# 小喵 Living Buddy

学而思小喵掌机（ESP32-D0WD，160×128 彩屏，六个按键）上的幼儿电子宠物。一颗蛋孵出一只由硬件噪声和孩子自己的敲击节奏混合出来的 Buddy，每台机器都不一样；几台机器靠近，它们会自己互相认识、挥手、送果子、组成乐队合奏同一首歌。

不联网、不识字也能玩、没有惩罚、没有设置页。

![主页](docs/screens/sheet_1_home.png)

## 怎么玩

| 按键 | 主页上 |
| --- | --- |
| ← → | 在底部图标间移动：喂食、音乐、抱抱、睡觉、朋友 |
| A | 打开选中的图标 |
| ↑ | 摸摸它（长按是一直抚摸）；有朋友在时变成挥手 |
| ↓ | 我的：成长卡、贴纸册、朋友墙（卡片页按 ↑ 调音量：轻 / 标准 / 响） |
| B | 戳它一下；在别的画面里是返回 |
| 长按 B 5 秒 | 暂时离开附近的朋友，自己玩 |
| 长按 A 5 秒 | 回到朋友中间（默认自动加入） |
| 我的页面里同时按住 ← 和 B 3 秒 | 重新开始（还会再确认一次） |

音乐画面里：按 A 弹下一拍，按住 A 是八音盒，方向键弹 1 2 3 5。几台机器一起进来就是乐队，各弹一个声部，《两只老虎》会变成轮唱；只要有一个孩子在按，全桌一起响。

12 个彩蛋各有一张贴纸、一段演出和一首自己的曲子。Buddy 闲下来会“做白日梦”，用图画提示还没找到的彩蛋。完整清单和设计理由见 [docs/DESIGN.md](docs/DESIGN.md)。

## 目录

```
firmware/src/
  main.cpp                 帧循环，把各模块接起来
  world_*.cpp pet_world.*  玩法规则：纯 C++，不依赖 Arduino，可在电脑上测试
  secrets.* songbook.*     彩蛋表、歌本
  scene_*.cpp ui_*.cpp     画面：只读取世界状态
  buddy_sprites.*          六种 Buddy 的字符画、配色、眼睛、头饰
  sound_score.*            乐谱：每个音效是一小段音乐（只有数据）
  synth_engine.*           合成器：复音、混音、响度控制（纯 C++）
  sound_synth.*            扬声器驱动（PWM + I2S）与播放队列
  ble_proximity.*          蓝牙信标、朋友识别、共享时钟
  sensors.* hardware.*     传感器与灯、屏幕与按键
  buddy_dna.*              DNA、成长、存档
tests/                     test_firmware.py 运行 tests/cpp 下的全部测试和画面回归
tools/                     预览、备份、烧录
```

## 开发

需要 `clang++`、Python 3 和 PlatformIO（`python3 -m pip install platformio`）。

编译固件（第一次会下载工具链和图形库）：

```bash
pio run -d firmware
```

运行全部测试（约 10 秒，不需要机器）：

```bash
python3 -m unittest discover -s tests
```

不用机器就能看画面、听声音，结果在 `build/preview/`：

```bash
python3 tools/preview.py
```

## 烧录

可以同时写多台机器。先备份，再烧录；宠物存档会保留：

```bash
tools/backup_flash.sh /dev/cu.usbmodem101 /dev/cu.usbmodem1101
```

```bash
tools/flash_firmware.sh /dev/cu.usbmodem101 /dev/cu.usbmodem1101 --force
```

请用这个脚本，不要用 `pio run -t upload`：后者会往 0xE000 写入 `boot_app0.bin`，而那里是本分区表里存宠物的 NVS 的最后一页。

串口（115200）输入 `status` 会打印一行状态，另外还有 `tap_a` `tap_b` `tap_up` `tap_down` `tap_left` `tap_right` `gift` `duet` `coo` 用于远程操作。
