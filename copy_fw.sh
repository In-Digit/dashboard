#!/bin/bash

# 1. Извлекаем имя проекта из CMakeLists.txt
PROJECT_NAME=$(grep -oP 'project\(\K[^)]+' CMakeLists.txt | head -1)

if [ -z "$PROJECT_NAME" ]; then
    echo "Не удалось определить имя проекта. Использую 'app'."
    PROJECT_NAME="app"
fi

# 2. Очищаем и создаём папку назначения
rm -rf /mnt/c/temp/fw
mkdir -p /mnt/c/temp/fw

# 3. Копируем bootloader и partition table
cp build/bootloader/bootloader.bin /mnt/c/temp/fw/
cp build/partition_table/partition-table.bin /mnt/c/temp/fw/

# 4. Копируем основной образ приложения
cp build/${PROJECT_NAME}.bin /mnt/c/temp/fw/

# 5. Если есть storage.bin (может отсутствовать) – копируем
if [ -f build/storage.bin ]; then
    cp build/storage.bin /mnt/c/temp/fw/
fi

# 6. Выводим список скопированных файлов
echo "Скопированы файлы:"
ls -l /mnt/c/temp/fw/