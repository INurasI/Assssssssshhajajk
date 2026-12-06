# android/ — платформенный слой Android-порта

Этот каталог содержит Android-слой порта Mini Ninjas (жизненный цикл
NativeActivity, окно, аудио AAudio, ввод геймпада, гаптика, упаковка APK).
Игровая логика и сгенерированная трансляция — общие со Switch-сборкой
(каталоги `src/`, `shaders/`, `tools/`, `generated-perf/`).

## Происхождение кода (provenance)

| Файл | Источник | Лицензия источника |
|------|----------|--------------------|
| `native/android_app_context.*` | `rex/ui/windowed_app_context_switch.*` nx-mod/rexglue-sdk-nx @ `678f3ff2` + `dm/android/front_android.c` nxnative-android @ `d23d7a3` | BSD-3-Clause / MIT |
| `native/android_window.*`, `native/android_surface.*` | `rex/ui/window_switch.*`, `rex/ui/surface_switch.*` nx-mod/rexglue-sdk-nx @ `678f3ff2` | BSD-3-Clause |
| `native/windowed_app_main_android.cpp` | `rex/ui/windowed_app_main_switch.cpp` nx-mod/rexglue-sdk-nx + `dm/android/front_android.c` nxnative-android | BSD-3-Clause / MIT |
| `native/android_audio_system.*` | `rex/audio/switch/switch_audio_system.*` nx-mod/rexglue-sdk-nx + `dm/android/coreaudio_aaudio.c` nxnative-android | BSD-3-Clause / MIT |
| `native/android_input_driver.*` | `rex/input/switch/switch_input_driver.*` nx-mod/rexglue-sdk-nx + `dm/android/front_android.c` nxnative-android | BSD-3-Clause / MIT |
| `native/haptics_android.*` | `dm/android/haptics_android.c` nxnative-android @ `d23d7a3` | MIT |
| `apk/AndroidManifest.xml` | `dm/android/apk/AndroidManifest.xml` nxnative-android | MIT |
| `tools/build_apk.py` | `dm/android/tools/build_apk.py` nxnative-android | MIT |
| `../src/minininjas_gpu_android.cpp` | новый файл; контракт `src/minininjas_gpu.h` mini-ninjas-nx @ `7c83f001` | GPL-3.0 |

Адаптированные файлы несут заголовки с атрибуцией. Комбинированная работа —
GPL-3.0-or-later (см. `../LICENSE`, `../NOTICE`).

## Архитектура

```
NativeActivity (apk/AndroidManifest.xml, libminininjas.so)
  └─ android_native_app_glue → android_main (windowed_app_main_android.cpp)
       ├─ AndroidWindowedAppContext (цикл UI поверх ALooper)
       ├─ WindowedApp "minininjas" (src/main.cpp, REX_DEFINE_APP)
       │    └─ ReXApp → рантайм ReXGlue (ядро Xbox 360, XMA, VFS)
       │         ├─ IGraphicsSystem = rex::graphics::vulkan::VulkanGraphicsSystem
       │         │    (пока generic Xenos-эмуляция; фаза 3 — нативный ring reader)
       │         ├─ AudioSystem  = AndroidAudioSystem (AAudio)
       │         └─ InputSystem  = AndroidInputDriver (NDK input events)
       └─ окно: WindowAndroid → AndroidNativeWindowSurface (VK_KHR_android_surface)
```

## Сборка

```sh
# 1. SDK и сабмодули (пин + 12 игровых патчей + patches/android-*.patch)
scripts/prepare-sdk.sh
# 2. Хост-инструмент codegen и трансляция (нужен assets/game/default.xex,
#    SHA-256 2747afb1…, пользовательская копия игры — не коммитить!)
scripts/build-host.sh
scripts/generate.sh
# 3. NDK-сборка (нужен ANDROID_HOME с NDK r27+ и build-tools)
scripts/build-android.sh arm64-v8a android-29
# 4. APK (нужен JDK: keytool)
python3 android/tools/build_apk.py --lib build/android/libminininjas.so --out mini-ninjas.apk
adb install -r mini-ninjas.apk
```

Игровые файлы (сцены, катсцены) раскладываются в
`Android/data/org.minininjas.android/files/game/`; путь переопределяется
cvar `game_root` (см. `docs/INTEGRATION.md`).

## Что осталось (см. docs/INTEGRATION.md)

- Фаза 2: прогнать codegen на реальном XEX, вывести первые кадры, свести
  пути сейвов/конфигов (`RexSwitchFallbackExecutablePath` из `switch_heap.cpp`
  не используется в Android-сборке).
- Фаза 3: нативный Vulkan ring reader поверх `minininjas_gpu.cpp` (декод PM4
  игры) с бэкендом по мотивам nfsmw-nx `nfsmw_nativo_*`; библиотека шейдеров
  `.dslib` и патч травы.
- Фаза 4: оптимизации (local_regs уже включены; busy-wait, selective
  read-back, resolve-swap).
- Валидация на устройстве: AAudio-тайминг, гаптика, фокус/жизненный цикл,
  Adreno/Mali-специфика (см. `spv_android.py`-класс исправлений из
  nxnative-android, когда шейдеры перейдут в офлайн-трансляцию).
