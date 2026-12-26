# 小喵 Living Buddy

**给学而思小喵掌机写的开源电子宠物固件。** 一颗蛋孵出一只独一无二的 Buddy；几台机器放在一起，它们会自己认识、挥手、送果子、组成乐队合奏同一首歌。

*Open-source virtual pet firmware for the Xiaomiao ESP32 handheld. [English summary below.](#english)*

![孵蛋、主页、三个朋友聚会、乐队合奏、墨镜派对、友谊烟花](docs/screens/cover.png)

为 2 至 6 岁、还不识字的孩子设计：

- **看图就懂**：屏幕上没有文字，只有按键上印着的 A、B 和简谱数字。
- **没有错误操作**：按错的音也是音乐，数值降到一定程度就停，不会生病，不会死。
- **不联网**：没有账号，没有广告，不收集数据。机器之间只用蓝牙广播打招呼。
- **没有设置页**：开机就能玩。

> 这是个人爱好项目，与学而思（好未来）没有关系，也未获其授权或认可。“学而思”“小喵”等名称归各自的权利人所有。刷机会替换原厂固件，**请先备份**，风险自负。

## 有什么

**每台都不一样的宠物。** 外形、颜色、眼睛、头饰和音色，由硬件噪声和孩子敲蛋壳的节奏混合决定。共有 18 种 Buddy：猫、兔、龙、企鹅、机器人、幽灵、六角恐龙、史莱姆、仙人掌、水豚、胖猫、鸭子、大鹅、蘑菇、章鱼、猫头鹰、蜗牛、乌龟。

![18 种 Buddy](docs/screens/sheet_6_buddies.png)

**一起玩才最热闹。** 不用配对，靠近就算在一起。一台触发彩蛋，附近所有机器一起看。

![两台、三台、五台机器在一起](docs/screens/sheet_2_friends.png)

**真的乐队。** 五首歌：《小星星》《欢乐颂》《玛丽有只小羊羔》《茉莉花》《两只老虎》。

- 一个人弹时，歌会等着孩子，按一下走一拍，乱按也好听。
- 几台机器一起弹时，各弹一个声部，每两小节轮换；《两只老虎》会变成轮唱。
- 三台实机合奏时，相互差 8 至 13 毫秒（中位数），听起来就是同时。

![喂食、独奏和乐队](docs/screens/sheet_3_games.png)

**12 个彩蛋。** 每个都有一张贴纸、一段演出和一首自己的曲子。Buddy 闲下来会“做白日梦”，用图画提示还没找到的那些。

<details>
<summary>看彩蛋画面（剧透）</summary>

![十二个彩蛋](docs/screens/sheet_5_secrets.png)

触发方法见[设计说明](docs/DESIGN.md#12-个彩蛋)。

</details>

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

音乐画面里：按 A 弹下一拍，按住 A 是八音盒，方向键弹 1 2 3 5。只要有一个孩子在按，全桌一起响。

## 硬件

| 部件 | 型号与引脚 |
| --- | --- |
| 主控 | ESP32-D0WD，4 MB 闪存 |
| 屏幕 | ST7735，160×128，SPI：SCLK 18、MOSI 23、CS 5、DC 4、RST 19 |
| 按键 | ↑ 2、↓ 13、← 27、→ 35、A 34、B 12 |
| 声音 | PWM 14；I2S：BCLK 25、WS 32、DOUT 33 |
| 传感器 | 光线 36、温度 39（ADC） |
| 灯 | I2C 地址 0x40，SCL 15、SDA 21 |

引脚写在 [hardware.h](firmware/src/hardware.h) 和 [sensors.h](firmware/src/sensors.h)。只在三台同款机器上测试过，都没有运动传感器和麦克风；如果你的机器有运动传感器（I2C 0x68），会多出摇晃、倾斜的玩法，但这部分没有在实机上验证过。

## 刷到自己的机器上

需要 Python 3 和 PlatformIO。开发和测试都在 macOS 上进行；Linux 应该也可以，串口名通常是 `/dev/ttyACM0` 或 `/dev/ttyUSB0`。

**1. 下载并编译。** 第一次会下载工具链和图形库。

```bash
git clone https://github.com/atovk/xiaomiao-living-buddy.git
```

```bash
cd xiaomiao-living-buddy
```

```bash
python3 -m pip install platformio
```

```bash
pio run -d firmware
```

**2. 备份原厂固件。** 把 `/dev/cu.usbmodem101` 换成你的串口。文件存进 `backups/`，请自己留好，不要公开分享：里面是原厂固件和你这台机器的数据。

```bash
tools/backup_flash.sh /dev/cu.usbmodem101
```

**3. 烧录。** 可以一次写多个串口的机器。以后升级也用这条命令，宠物会保留。

```bash
tools/flash_firmware.sh /dev/cu.usbmodem101 --force
```

请用这个脚本，不要用 `pio run -t upload`：后者会往 0xE000 写入 `boot_app0.bin`，而那里是本分区表里存宠物的 NVS 的最后一页。

**想换回原厂固件**，把备份整个写回去：

```bash
esptool.py --port /dev/cu.usbmodem101 write_flash 0x0 backups/你的备份.bin
```

## 开发

没有机器也能改：玩法规则、画面和声音都能在电脑上运行。需要 `clang++`；先编译过一次固件，图形库才会就位。

运行全部测试（约 10 秒）：

```bash
python3 -m unittest discover -s tests
```

生成全部画面（PNG）和声音（WAV），放在 `build/preview/`：

```bash
python3 tools/preview.py
```

```
firmware/src/
  main.cpp                 帧循环，把各模块接起来
  world_*.cpp pet_world.*  玩法规则：纯 C++，不依赖 Arduino，可在电脑上测试
  secrets.* songbook.*     彩蛋表、歌本
  scene_*.cpp ui_*.cpp     画面：只读取世界状态
  buddy_art.*              18 种 Buddy 的字符画和点缀色（只有数据）
  buddy_sprites.*          把字符画画出来：配色、眼睛、头饰、动作
  sound_score.*            乐谱：每个音效是一小段音乐（只有数据）
  synth_engine.*           合成器：复音、混音、响度控制（纯 C++）
  sound_synth.*            扬声器驱动（PWM + I2S）与播放队列
  ble_proximity.*          蓝牙信标、朋友识别、共享时钟
  sensors.* hardware.*     传感器与灯、屏幕与按键
  buddy_dna.*              DNA、成长、存档
tests/                     test_firmware.py 运行 tests/cpp 下的全部测试和画面回归
tools/                     预览、备份、烧录
docs/DESIGN.md             设计理由、声音与多机同步的做法、踩过的坑
```

机器的串口（115200）输入 `status` 会打印一行状态，另外还有 `tap_a` `tap_b` `tap_up` `tap_down` `tap_left` `tap_right` `gift` `duet` `coo` 用于远程操作。

欢迎提 issue 和 PR。动手前请先看[设计说明](docs/DESIGN.md)里的原则，尤其是这几条：

- 屏幕只用纯黑底和细亮线，不做实心填充，不放文字。
- `PersistentSave` 的大小固定为 148 字节，改了会让所有已有的宠物读不出来。
- 有意修改画面后，先看预览，再用 `UPDATE_SCREENS=1 python3 -m unittest discover -s tests` 更新基准。

## English

Living Buddy is unofficial, open-source firmware that turns the Xiaomiao handheld (ESP32, 160×128 screen, six
buttons) into a virtual pet for children aged 2 to 6 who cannot read yet.

- An egg hatches into one of 18 kinds of pet. Its look and sound come from hardware noise and the rhythm of the
  child's own taps.
- No text on screen, no wrong moves, no penalties, no Wi-Fi, no accounts, no data collection.
- Consoles near each other find one another over Bluetooth beacons, without pairing. The pets wave, share fruit, and
  play five songs as a band, each console with its own part.
- Twelve hidden shows to discover, each with a sticker and a tune.
- Game rules, screens and sound all run on a computer too, so you can test and preview without a console.

Build with `pio run -d firmware`. Back up the factory firmware with `tools/backup_flash.sh <port>`, then flash with
`tools/flash_firmware.sh <port> --force`. Do not use `pio run -t upload`: it overwrites part of the saved pet.

This is a hobby project. It is not affiliated with or endorsed by TAL Education Group (学而思).

## 许可证

[MIT](LICENSE) © 2026 atovk。可以自由使用、修改和分发，保留版权声明即可。

18 种 Buddy 的种类来自 Anthropic 的 [claude-desktop-buddy](https://github.com/anthropics/claude-desktop-buddy)（MIT）：猫、兔、龙、企鹅、机器人、幽灵的字符画由它改编，其余 12 种为本项目重画。编译时下载的 Adafruit 图形库、Arduino-ESP32 等各有自己的许可证，见[第三方声明](THIRD_PARTY_NOTICES.md)。
