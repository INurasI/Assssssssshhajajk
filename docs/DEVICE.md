# Руководство по устройству (Android)

Полный цикл: от чистой копии репозитория до запуска игры на аппарате.
CI (`android-compile`, `android-link`) покрывает сборку и линк
`libminininjas.so`; на устройстве нужна собственная копия `default.xex`.

## Требования

| Компонент | Минимум |
|-----------|---------|
| Устройство | arm64-v8a, Android 10 (API 29) |
| GPU | Vulkan 1.1 (Adreno 6xx / Mali-Gxx / Xclipse и новее) |
| Сборочная машина | Linux x86_64, CMake ≥ 3.24, Ninja, Python 3.9+, JDK 17 |
| Android SDK/NDK | NDK r27 (clang 18, libc++), `ANDROID_HOME` |
| Место на устройстве | ~1.5 ГБ (APK + игровые файлы + кэш шейдеров) |

## 1. Подготовка SDK

```sh
scripts/prepare-sdk.sh
```

Клонирует rexglue-sdk-nx @ `678f3ff2` в `sdk/` и применяет 25 патчей из
`patches/` в порядке `SHA256SUMS`: 12 игровых (донор mini-ninjas-nx) +
13 платформенных `android-0001..0013` (bionic/NDK-совместимость, контракты
заголовочного слоя, статическая линковка SDK-библиотек). Скрипт отказывается
работать, если `sdk/` уже существует.

## 2. Игровой файл `default.xex`

Положите **свою** копию в `assets/game/default.xex`. Файл проверяется:

* размер — 7 712 768 байт;
* SHA-256 — `2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`;
* Title ID — `534307E4`.

Репозиторий не содержит и не скачивает игровые файлы. Остальные ресурсы
(`scenes/`, `movies/` и т.д.) возьмите из той же копии игры, что и XEX.

## 3. Сборка

```sh
scripts/build-host.sh && scripts/generate.sh   # PPC→C++ (нужен default.xex)
scripts/build-android.sh                       # arm64-v8a, android-29, Release
python3 android/tools/build_apk.py \
    --lib build/android/libminininjas.so --out mini-ninjas.apk
```

`build-android.sh` конфигурирует Ninja-сборку с `MINININJAS_TARGET=android`;
для отладочной проверки линковки без игровых данных есть режим
`MINININJAS_LINK_SMOKE=ON` (используется в CI).

## 4. Установка и игровые файлы

```sh
adb install -r mini-ninjas.apk
adb push --sync game/. /sdcard/Android/data/org.minininjas.android/files/game/
```

Структура каталогов приложения (`org.minininjas.android`):

| Переменная | Путь | Назначение |
|------------|------|------------|
| `MINININJAS_GAME_ROOT` | `Android/data/org.minininjas.android/files/game/` | `default.xex`, `scenes/`, `movies/` |
| `MINININJAS_SAVE_ROOT` | `.../files/saves/` | сохранения |
| `MINININJAS_CACHE_ROOT` | `.../files/cache/` | кэш шейдеров (`minininjas_shader_cache`) |

Первый запуск генерирует кэш шейдеров; повторные запуски быстрее.

## 5. Диагностика

```sh
adb logcat -s minininjas rex
```

Полезные cvars (конфиг или командная строка отладочного билда):

| Cvar | Назначение |
|------|------------|
| `minininjas_gpu_verify` | сверка зеркала регистров ридера с регистровым файлом после нарисованных примитивов (методология NXR-наблюдателя); штатно выключен |
| `minininjas_fps_limit` | ограничение FPS (0 = без ограничения) |
| `minininjas_full_frame` | полнокадровая отрисовка (совместимость) |
| `minininjas_partial_submit_draws` | частичная отправка нарисованных команд |

## 6. Замеры (фаза 4)

Для аттестации соберите на устройстве по каждому сценарию:

1. время загрузки (холодный старт / тёплый старт с кэшем шейдеров);
2. усреднённый FPS и 1% low (30–60 с геймплея);
3. время кадра CPU/GPU (systrace / `gfxinfo`);
4. потребление памяти (`dumpsys meminfo org.minininjas.android`).

Замеры фиксируются в `docs/performance.md` с моделью устройства,
версией драйвера и параметрами сборки.
