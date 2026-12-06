# Ход интеграции — Mini Ninjas → Android (Vulkan)

Живой журнал фаз из [DONOR_AUDIT.md §10](DONOR_AUDIT.md). Обновляется после
каждого шага. Сокращения: MN-NX = mini-ninjas-nx, NXNA = nxnative-android,
NXR = NativeXRenderer, NFS = nfsmw-nx.

## Фаза 0 — Аудит доноров ✅ (2026-12-06)

- `docs/DONOR_AUDIT.md` (рус.) / `DONOR_AUDIT.en.md` (англ.): коммиты доноров,
  переиспользуемые файлы, проблемы совместимости, лицензии, provenance, план.
- Доноры клонированы и изучены на точных коммитах (см. §1 аудита).

## Фаза 1 — Каркас Android-хоста 🔨 (в работе)

Сделано:

- [x] Репозиторий: `LICENSE` (GPL-3.0), `LICENSES/`, `NOTICE` (много-донорная
      атрибуция), `.gitignore` (генераты и game-данные исключены).
- [x] Импорт игрового слоя MN-NX @ `7c83f001` (GPL-3.0): `src/`, `shaders/`,
      `tools/`, `patches/`, `minininjas.toml`, `docs/building.md` и др.
- [x] `scripts/prepare-sdk.sh`: пин nx-mod/rexglue-sdk-nx @ `678f3ff2`,
      12 игровых патчей + `patches/android-0001-sdk-android-platform.patch`
      (Android-ветки CMake без SDL, shim AAudio-бэкенда, фабрика input-драйвера)
      + `patches/android-0002-sdk-chrono-fallback.patch` (переносимый fallback
      `clock_time_conversion` для libc++ без C++20-chrono; найден при
      компиляционной проверке). Все 14 патчей проверены: применяются чисто,
      контрольные суммы в `patches/SHA256SUMS`.
- [x] Платформенный слой `android/native/` (см. `android/README.md` —
      provenance-таблица): `AndroidWindowedAppContext`, `WindowAndroid`,
      `AndroidNativeWindowSurface`, NativeActivity-вход (`android_main`),
      `AndroidAudioSystem` (AAudio, драйвер-контракт как у Switch-бэкенда),
      `AndroidInputDriver` (NDK input events, 4 слота, XInput-раскладка),
      `haptics_android` (JNI-вибратор).
- [x] Игровой TU `src/minininjas_gpu_android.cpp`: `CreateGraphicsSystem()`
      возвращает `rex::graphics::vulkan::VulkanGraphicsSystem` (generic
      Xenos-путь SDK).
- [x] Сборка: верхний `CMakeLists.txt` (MINININJAS_TARGET=android|switch,
      Switch-путь донора сохранён), `scripts/build-android.sh`,
      `android/tools/build_apk.py`, `android/apk/AndroidManifest.xml`
      (NativeActivity, hasCode=false).

Осталось (для полной Фазы 1):

- [ ] Сборка под NDK r27+ и линковка (в песочнице нет NDK — проверить
      сигнатуры Window/WindowedAppContext против свежего SDK при первой
      компиляции; места возможных правок помечены в коде).
- [ ] `android_native_app_glue` из NDK (`sources/android/native_app_glue`) —
      подключён в CMake, проверить путь в конкретном NDK.
- [ ] Прогон SDK-тестов хоста и smoke-тест APK на устройстве.

## Фаза 2 — Рекомпилированная игра загружается ⏳

- [x] Конвейер codegen готов: `scripts/generate.sh` (проверка SHA-256
      `2747afb1…`, `rexglue codegen minininjas.toml`, `patch_coroutines.py`,
      `optimize_codegen.cjs` → `generated-perf/`).
- [ ] Получить `default.xex` от пользователя (Google Drive-файл — см.
      DONOR_AUDIT §6; в репозиторий не попадает), прогнать codegen.
- [ ] Пути игры на Android: `game_root` →
      `Android/data/org.minininjas.android/files/game/`; сейвы →
      `files/saves/`; конфиг `minininjas.toml`-аналог рядом. Проверить,
      какие из `src/switch_heap.cpp`-хуков нужны Android-сборке
      (`RexSwitchFallbackExecutablePath` не используется).
- [ ] Первые кадры через generic Vulkan-эмуляцию; регресс-тесты поведения
      игры (аудио-фиксы XMA, корутины) из docs/porting.md.

## Фаза 3 — Нативный Vulkan ring reader ⏳

- [ ] Порт декода PM4 из `src/minininjas_gpu.cpp` (игровая логика MN-NX:
      ожидания D3D, resolve, регионы→полный кадр, MSAA) на Vulkan-бэкенд по
      архитектуре NFS `app/src/nfsmw_nativo_*` (3-слотовые кадры,
      resolve-swap, texture cache с untiling, pipeline cache).
- [ ] Офлайн-трансляция шейдеров (XenosRecomp-конвейер NFS
      `shaders/XenosRecomp`, MIT) + библиотека `.dslib` (MN-NX
      `shaders/ds_shader_library.*`) + Android-фиксы SPIR-V по мотивам
      NXNA `tools/spv_android.py`.
- [ ] Верификация через observer/trace-методологию NXR (`src/observer.cpp`,
      `src/trace.cpp`).
- [ ] Патч травы (`minininjas_foliage_spirv.h`) и рефракции воды.

## Фаза 4 — Оптимизации ⏳

- [ ] Уже включено: guarded helper/direct-call + `local_regs` (MN-NX
      `tools/perf/*`, архитектурно-независимо).
- [ ] Busy-wait taming (NFS docs), zero-alloc ring-поток, выборочный
      read-back (64×64 экспозиция), resolve-swap, LTO/PGO под NDK-clang
      (аналог GCC-проходов донора).
- [ ] Замеры по методологии NFS `docs/measuring.md`; тепловые лимиты
      телефона.

## Контроль качества

| Проверка | Статус |
|----------|--------|
| `sha256sum -c patches/SHA256SUMS` (14 патчей) | ✅ |
| Применение 14 патчей к чистому SDK @ `678f3ff2` | ✅ |
| `bash -n scripts/*.sh` | ✅ |
| `python3 -m py_compile android/tools/build_apk.py tools/*.py` | ✅ |
| `node --check tools/perf/*.cjs` | ✅ |
| Компиляция `src/minininjas_gpu_android.cpp` против заголовков патченого SDK (zig c++ / libc++, C++23) | ✅ объект собран |
| NDK-сборка (arm64-v8a) | ⏳ требуется NDK (r27+, Clang 18+) |
| Устройство | ⏳ |
