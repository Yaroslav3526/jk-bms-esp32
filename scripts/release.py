# Після збірки створює в папці release/ два файли для розповсюдження (<плата> - назва середовища:
# esp32c3 або esp32s3cam):
#   jk-bms-<плата>-<версія>-full.bin  - повний образ (bootloader + таблиця розділів + прошивка),
#                                       записується з адреси 0x0 на чисту плату
#   jk-bms-<плата>-<версія>-ota.bin   - лише прошивка, для оновлення через сторінку Налаштування
# Версія береться з FW_VERSION в include/config.h.

Import("env")
import os
import re
import shutil

APP_BIN = "$BUILD_DIR/${PROGNAME}.bin"


def fw_version():
    path = os.path.join(env.subst("$PROJECT_DIR"), "include", "config.h")
    with open(path, encoding="utf-8") as f:
        m = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', f.read())
    return m.group(1) if m else "dev"


def make_release(source, target, env):
    out_dir = os.path.join(env.subst("$PROJECT_DIR"), "release")
    os.makedirs(out_dir, exist_ok=True)
    name = "jk-bms-%s-%s" % (env.subst("$PIOENV"), fw_version())
    full_bin = os.path.join(out_dir, name + "-full.bin")
    ota_bin = os.path.join(out_dir, name + "-ota.bin")

    # bootloader, partitions, boot_app0 - PlatformIO вже знає їх адреси
    images = env.Flatten(env.get("FLASH_EXTRA_IMAGES", [])) + ["$ESP32_APP_OFFSET", APP_BIN]
    env.Execute(" ".join(
        ['"$PYTHONEXE"', '"$OBJCOPY"', "--chip", env.BoardConfig().get("build.mcu"),
         "merge_bin", "-o", '"%s"' % full_bin] + ['"%s"' % env.subst(str(x)) for x in images]))

    shutil.copyfile(env.subst(APP_BIN), ota_bin)
    print("\n*** Release: %s\n***          %s\n" % (full_bin, ota_bin))


env.AddPostAction(APP_BIN, make_release)
