#!/usr/bin/env python3
"""Сборка и прошивка BLACK BOX через arduino-cli.

    python tools/install.py            спросит плату, экран, тач, что зашить сразу, порт
    python tools/install.py --again    повторить прошлый выбор
    python tools/install.py --build    только собрать, без прошивки

Настройки экрана передаются флагами компилятора, поэтому TFT_eSPI/User_Setup.h трогать не нужно.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAST = os.path.join(ROOT, "tools", "last_build.json")

BOARDS = {
    "esp32":  {"name": "ESP32 DevKit", "fqbn": "esp32:esp32:esp32:PartitionScheme=huge_app", "core": "esp32:esp32",
               "url": "https://espressif.github.io/arduino-esp32/package_esp32_index.json",
               "tft": {"MISO": 19, "MOSI": 23, "SCLK": 18, "CS": 15, "DC": 2, "RST": 4}, "touch": 5},
    "esp32s3": {"name": "ESP32-S3 DevKit", "fqbn": "esp32:esp32:esp32s3:PartitionScheme=huge_app", "core": "esp32:esp32",
                "url": "https://espressif.github.io/arduino-esp32/package_esp32_index.json",
                "tft": {"MISO": 13, "MOSI": 11, "SCLK": 12, "CS": 10, "DC": 8, "RST": 9}, "touch": 15},
    "pico":   {"name": "Raspberry Pi Pico", "fqbn": "rp2040:rp2040:rpipico:flash=2097152_524288", "core": "rp2040:rp2040",
               "url": "https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json",
               "tft": {"MISO": 16, "MOSI": 19, "SCLK": 18, "CS": 17, "DC": 20, "RST": 21}, "touch": 22},
    "picow":  {"name": "Raspberry Pi Pico W", "fqbn": "rp2040:rp2040:rpipicow:flash=2097152_524288", "core": "rp2040:rp2040",
               "url": "https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json",
               "tft": {"MISO": 16, "MOSI": 19, "SCLK": 18, "CS": 17, "DC": 20, "RST": 21}, "touch": 22},
}
DISPLAYS = {
    "ili9341": ("2.8\" 320x240 ILI9341", ["-DILI9341_DRIVER"], 28),
    "st7789":  ("2.8\" 320x240 ST7789", ["-DST7789_DRIVER", "-DTFT_WIDTH=240", "-DTFT_HEIGHT=320"], 28),
    "st7735":  ("1.8\" 160x128 ST7735", ["-DST7735_DRIVER", "-DST7735_BLACKTAB", "-DTFT_WIDTH=128", "-DTFT_HEIGHT=160"], 18),
    "none":    ("без экрана (только сайт)", ["-DILI9341_DRIVER"], 0),
}
LIBS = ["TFT_eSPI", "RF24", "RadioLib", "NimBLE-Arduino"]


def find_cli():
    p = shutil.which("arduino-cli")
    if p:
        return p
    for c in [r"C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
              "/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli",
              os.path.expanduser("~/.local/bin/arduino-cli")]:
        if os.path.exists(c):
            return c
    sys.exit("arduino-cli не найден. Поставь Arduino IDE 2 или arduino-cli: https://arduino.github.io/arduino-cli/")


def ask(title, options, default=None):
    keys = list(options)
    print("\n" + title)
    for i, k in enumerate(keys, 1):
        label = options[k] if isinstance(options[k], str) else options[k][0] if isinstance(options[k], tuple) else options[k]["name"]
        print("  %d) %s%s" % (i, label, "  [по умолчанию]" if k == default else ""))
    while True:
        a = input("> ").strip()
        if not a and default:
            return default
        if a.isdigit() and 1 <= int(a) <= len(keys):
            return keys[int(a) - 1]


def yes(q, default=True):
    a = input("%s [%s] " % (q, "Y/n" if default else "y/N")).strip().lower()
    return default if not a else a.startswith(("y", "д"))


def run(cmd, check=True):
    print("$ " + " ".join('"%s"' % c if " " in c else c for c in cmd))
    r = subprocess.run(cmd)
    if check and r.returncode:
        sys.exit("команда завершилась с ошибкой %d" % r.returncode)
    return r.returncode


def flags_for(c):
    b = BOARDS[c["board"]]
    tft = dict(b["tft"], **c.get("pins", {}))
    name, drv, size = DISPLAYS[c["display"]]
    f = ["-DUSER_SETUP_LOADED", "-DLOAD_GLCD", "-DLOAD_FONT2", "-DLOAD_FONT4", "-DSUPPORT_TRANSACTIONS",
         "-DSPI_FREQUENCY=40000000", "-DSPI_READ_FREQUENCY=20000000", "-DSPI_TOUCH_FREQUENCY=2500000"] + drv
    f += ["-DTFT_%s=%d" % (k, v) for k, v in tft.items()]
    f.append("-DBB_DISPLAY=%d" % size)
    if c.get("touch") and size == 28:
        f.append("-DTOUCH_CS=%d" % b["touch"])
    p = c.get("preset")
    if p:
        f += ["-DBB_PRESET=%d" % p["id"], "-DPRESET_CONTROL=%d" % p["control"], "-DPRESET_THEME=%d" % p["theme"],
              "-DPRESET_NRF=%d" % p["nrf"], "-DPRESET_CC=%d" % p["cc"], "-DPRESET_GPS=%d" % p["gps"], "-DPRESET_WEB=%d" % p["web"]]
    return " ".join(f)


def choose():
    c = {}
    c["board"] = ask("Плата:", BOARDS, "esp32")
    c["display"] = ask("Экран:", {k: v[0] for k, v in DISPLAYS.items()}, "ili9341")
    c["touch"] = DISPLAYS[c["display"]][2] == 28 and yes("Есть тач (XPT2046)?", False)
    b = BOARDS[c["board"]]
    print("\nПины экрана по умолчанию: " + ", ".join("%s=%d" % kv for kv in b["tft"].items()))
    if not yes("Оставить так?"):
        c["pins"] = {}
        for k, v in b["tft"].items():
            a = input("  %s [%d]: " % (k, v)).strip()
            if a.isdigit():
                c["pins"][k] = int(a)
    if yes("\nВыбрать управление, тему и модули сейчас? (иначе спросит сам прибор при первом запуске)", False):
        ctrl = ask("Управление:", {"0": "кнопка на плате", "1": "4 кнопки", "2": "джойстик", "3": "сайт"}, "0")
        theme = ask("Тема:", {"0": "Graphite", "1": "Night", "2": "Phosphor", "3": "Paper"}, "0")
        web = ask("Сеть:", {"0": "выключена", "1": "своя точка доступа", "2": "домашний Wi-Fi"}, "0")
        c["preset"] = {"id": int(time.time()) & 0x7FFFFFFF, "control": int(ctrl), "theme": int(theme), "web": int(web),
                       "nrf": int(yes("nRF24 подключён?")), "cc": int(yes("CC1101 подключён?", False)),
                       "gps": int(yes("GPS подключён?", False))}
    return c


def port_of(cli):
    out = subprocess.run([cli, "board", "list", "--format", "json"], capture_output=True, text=True).stdout
    try:
        data = json.loads(out)
        ports = [p["port"]["address"] for p in (data.get("detected_ports", data) if isinstance(data, dict) else data)]
    except (ValueError, KeyError, TypeError):
        ports = []
    if not ports:
        return input("Порт платы (например COM5 или /dev/ttyUSB0): ").strip()
    if len(ports) == 1:
        print("Порт: " + ports[0])
        return ports[0]
    return ask("Порт:", {p: p for p in ports}, ports[0])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--again", action="store_true")
    ap.add_argument("--build", action="store_true")
    ap.add_argument("--port")
    a = ap.parse_args()
    cli = find_cli()

    if a.again and os.path.exists(LAST):
        c = json.load(open(LAST, encoding="utf-8"))
    else:
        c = choose()
        json.dump(c, open(LAST, "w", encoding="utf-8"), indent=1)
    b = BOARDS[c["board"]]

    if yes("\nПроверить и поставить ядро платы и библиотеки?", not a.again):
        run([cli, "core", "update-index", "--additional-urls", b["url"]])
        run([cli, "core", "install", b["core"], "--additional-urls", b["url"]])
        run([cli, "lib", "install"] + LIBS)

    flags = flags_for(c)
    build = os.path.join(ROOT, "build", c["board"])
    run([cli, "compile", "--jobs", "3", "--fqbn", b["fqbn"], "--build-path", build,
         "--build-property", "compiler.cpp.extra_flags=" + flags,
         "--build-property", "compiler.c.extra_flags=" + flags, ROOT])
    if a.build:
        return
    port = a.port or port_of(cli)
    run([cli, "upload", "--fqbn", b["fqbn"], "--input-dir", build, "-p", port, ROOT])
    print("\nГотово. Монитор порта: %s monitor -p %s -c baudrate=115200" % (cli, port))


if __name__ == "__main__":
    main()
