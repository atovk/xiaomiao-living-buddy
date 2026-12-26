# Third-party notices

This project is released under the [MIT License](LICENSE). It contains or uses the following work by others.

## Included in this repository

### claude-desktop-buddy

The 18 kinds of pet are those of <https://github.com/anthropics/claude-desktop-buddy>. In `firmware/src/buddy_art.cpp`
the drawings of the cat, rabbit, dragon, penguin, robot and ghost are adapted from that project; the other twelve were
redrawn for this one. It is published under the MIT License:

> Copyright 2026 Anthropic, PBC.
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
> documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
> rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
> permit persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of
> the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
> THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
> TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.

None of the GIF artwork of that project is used here.

### Songs

The five songs are traditional or in the public domain: *Ah! vous dirai-je, maman* (Twinkle Twinkle Little Star),
Beethoven's *Ode to Joy*, *Mary Had a Little Lamb*, *Mo Li Hua* and *Frère Jacques* (两只老虎). The arrangements were
written for this project.

## Downloaded when you build (not in this repository)

PlatformIO fetches these. If you hand out a compiled firmware, their licences apply to it as well.

| Component | Licence |
| --- | --- |
| [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library) | BSD |
| [Adafruit ST7735 and ST7789 Library](https://github.com/adafruit/Adafruit-ST7735-Library) | MIT |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | MIT |
| [Arduino core for the ESP32](https://github.com/espressif/arduino-esp32) | LGPL-2.1 |
| [ESP-IDF](https://github.com/espressif/esp-idf) (inside the Arduino core) | Apache-2.0 |

PlatformIO also downloads *Adafruit seesaw Library* and *SD* (GPL-3.0), because the ST7735 library lists them as
dependencies. No code from either of them ends up in the firmware.
