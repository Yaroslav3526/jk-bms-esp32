#!/bin/sh
# Тести логіки без плати: g++ на комп'ютері (Linux/macOS, або WSL на Windows).
set -e
cd "$(dirname "$0")"
SRC=../src
g++ -std=gnu++17 -Wall -Wextra -I stub -I ../include -I $SRC test_uart.cpp $SRC/jk_uart_proto.cpp -o test_uart
g++ -std=gnu++17 -Wall -Wextra -I $SRC test_stats.cpp $SRC/stats_core.cpp -o test_stats
# копія / відновлення статистики: справжній stats.cpp з файловою системою в пам'яті (hoststub)
B=build_backup; rm -rf $B; mkdir -p $B
cp $SRC/stats.cpp $SRC/stats.h $SRC/stats_core.h ../include/config.h hoststub/settings.h hoststub/jk_ble.h $B/
g++ -std=gnu++17 -Wall -Wno-unused-function -I hoststub -I $B test_backup.cpp $SRC/stats_core.cpp -o test_backup
for D in "" "-DCONFIG_IDF_TARGET_ESP32S3"; do   # обсяги ESP32-C3 і ESP32-S3
  g++ -std=gnu++17 -Wno-unused-function $D -I hoststub -I $B test_backup.cpp $SRC/stats_core.cpp -o test_backup
  ./test_backup | tail -1
done
rm -rf $B
./test_uart
./test_stats
