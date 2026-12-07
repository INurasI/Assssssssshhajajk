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

- [x] Сборка под NDK r27+ — сигнатуры подтверждены в CI (NDK 27.3.13750724,
      clang++ aarch64-linux-android29, C++23, `-fsyntax-only`, 11 TU):
      run 47692913046 зелёный (2026-12-06). Правки по итогам: `ALooper_pollOnce`
      вместо `ALooper_pollAll`, публичный 1-арг.
      `ExecutePendingFunctionsFromUIThread`, `Semaphore::Release(count, out_prev)`,
      конфликт typedef `AAudioStream`, квалификация `conversion::`.
- [x] `android_native_app_glue` из NDK (`sources/android/native_app_glue`) —
      путь подтверждён в CI (NTU `windowed_app_main_android.cpp` компилируется).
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

## Фаза 3 — Нативный Vulkan ring reader ⏳ (ядро готово, 2026-12-06)

- [x] **Порт декода PM4 — ядро.** `src/minininjas_gpu.cpp` теперь трёхрежимный:
      `MINININJAS_DEKO3D` (Switch, как было), `MINININJAS_X360_VULKAN` (Android),
      headless (тесты). Переносимые интерфейсы SDK `rex/x360` (destinos,
      peticion, decodificador) включены без guard; вся игровая логика кольца
      (MMIO, PM4, ожидания D3D, scratch-зеркала) обща. Ring reader собирается
      во всех трёх режимах (проверено локально zig + в NDK CI).
- [x] **`src/minininjas_nativo_destinos.{h,cpp}` — `DestinosVulkan`
      (`rex::x360::DestinosNativos`)** по архитектуре NFS `nfsmw_nativo_*`:
      resolve-swap (текстура резолва по адресу назначения, Swap смотрит
      fetch constant 0 → `swap.dword[1]`), регион→полный кадр и 4x-поверхности
      (`rex/x360/deko/minininjas_full_frame.h`, portable constexpr),
      окклюзии (kFakeSampleCount), полная статистика C2–C6. Декод регистров —
      BSD-3 `rex/x360/decodificador.h`.
- [x] **GPU-seams (2026-12-06):** `DestinosVulkan` теперь работает с реальным
      Vulkan: изображения по (base, format, pitch) через VMA, clear-резолвы
      (копия с очисткой — реальный контент, титульный экран/видео), blit
      в `VulkanGuestOutputRefreshContext` через `Presenter::RefreshGuestOutput`
      с барьерами по контракту и submit на queue 0; гистограмма интервалов
      Swap (11 корзин) для замеров Фазы 4. `src/minininjas_cvars.cpp` —
      определения cvar для линковки Android без deko-бэкенда.
- [x] **Гибридный Vulkan-движок (2026-12-07, `425a047`):** рендеринг =
      гибрид «игровая логика + generic-конвейер». Ридер кольца сохраняет
      MMIO, D3D-ожидания, scratch-зеркала, frame-limiter и PGO; каждый пакет
      (type0/1/3, кроме WAIT_REG_MEM/EVENT_WRITE_ZPD/INTERRUPT — их политика
      авторитетно у ридера) форвардится в `ExecutePacket` движка
      `MotorVulkan` (подкласс `VulkanGraphicsSystem`):
      `VulkanCommandProcessor` рисует, переводит шейдеры (SPIR-V), кэширует
      текстуры, резолвит и презентует (`IssueSwap` → `RefreshGuestOutput`).
      Guard от straddle-пакетов на кольцевой границе. Создание движка
      отложено до окна/кернела (порядок «презентация раньше headless» —
      требование SDK). glslang-сабмодуль + include добавлены в CI.
- [x] **Оффлайн-трансляция шейдеров — в форме движка (`9ac7040`):**
      рантайм-трансляция Xenos→SPIR-V кэшируется между запусками
      (`InitializeShaderStorage`, title `534307E4`, Android —
      `MINININJAS_CACHE_ROOT`). Библиотека `.dslib` (MN-NX) подключена для
      идентификации шейдеров MN. **Не переиспользовано:** NXNA
      `tools/spv_android.py` — фиксы специфичны под их транслятор
      (`dmsh_xlate`, дескрипторы «всё в set 0», интерлок, NVN z/w-ремап):
      наш транслятор — SDK `spirv_translator`, другие конвенции; методология
      пост-прохода SPIR-V зафиксирована как ориентир (при необходимости
      мобильных обходов драйверов).
- [x] **Линк SDK graphics-стека (`73740fb`):** в CMake-линк добавлены
      `rex::core/filesystem/ui/input/audio/gpu-xenos` (одного `rex::runtime`
      для Vulkan-движка недостаточно); `tools/check_cmake_targets.py`
      валидирует rex::*-цели в CI.
- [x] **Верификация observer/trace по методологии NXR (`59e2e1c`):**
      cvar `minininjas_gpu_verify` — после каждого DRAW_INDX сверяются окна
      констант (VS/PS float + fetch) зеркала ридера и register file движка
      (доказательство полноты форвардинга). Трейс-сторона — гистограмма Swap
      (11 корзин) + REXLOG-выводы ридера. NXR observer-код не переиспользован
      напрямую: он завязан на их перехват D3D-вызовов и форк SDK
      («recomp change 26»), методология перенесена.
- [x] **Патч травы (`minininjas_foliage_spirv.h`) и рефракция воды:** SPIR-V
      хедеры перенесены и включены `minininjas_shaders.cpp` (CI TU);
      для гибридного пути шейдеры травы/воды рендерятся штатной трансляцией
      движка. Осталось: проверка на устройстве.
- [ ] Офлайн-трансляция шейдеров (XenosRecomp-конвейер NFS
      `shaders/XenosRecomp`, MIT) + библиотека `.dslib` (MN-NX
      `shaders/ds_shader_library.*` — подключены, TU собираются).
      Android-фиксы SPIR-V: инфраструктура готова (`minininjas_spv_audit.*`,
      аудит interlock/FragDepth/integer-input/sets при загрузке библиотеки,
      ран `47826439867`); сами переписывания — после данных с устройства.
- [x] Верификация через observer/trace-методологию NXR: перенесена как
      `VerificarEspejo()` (observer) + гистограмма Swap `IntervalosEntreSwaps`,
      `CostePresentar` и счётчики `estadisticas_` (trace; см. пункт выше).

## Фаза 4 — Оптимизации ⏳

> **Веха CI (2026-12-07, ран `47783780787`):** все джобы зелёные —
> `checks` (25 патчей), `android-compile` (17 TU), `android-link` (полный
> prepare-sdk + Ninja-сборка + линк `minininjas.so`, arm64-v8a/android-29/
> Release, LINK_SMOKE=ON) + **упаковка смоук-APK** (`build_apk.py`:
> aapt2/zipalign/apksigner, debug-подпись; артефакт `mini-ninjas-smoke-apk`).
> В ходе вехи исправлены баги `build_apk.py` (sorted(Path), cwd в run(),
> относительные пути). Дальше — замеры на устройстве (нужен
> `assets/game/default.xex`, см. [DEVICE.md](DEVICE.md)).

- [ ] Уже включено: guarded helper/direct-call + `local_regs` (MN-NX
      `tools/perf/*`, архитектурно-независимо).
- [x] Частично: zero-alloc — резервирование хранилищ в конструкторе
      `DestinosVulkan` (Phase 4-заметка в коде); frame limiter
      (`minininjas_frame_limiter.h`) в ring reader; resolve-swap как
      книпинг (без перекопирования) — база в `DestinosVulkan::Copiar`.
- [x] Busy-wait taming: WAIT_REG_MEM ридера спит короткими квантами и
      честно опрашивает; выборочный read-back — фейковые ZPD-счётчики
      (без GPU read-back). LTO: опция `MINININJAS_LTO` в CMake
      (IPO NDK-clang); PGO-хуки (`RexSwitchProfilerEnabled`) включены.
- [ ] PGO/LTO-замеры и выборочный read-back — уточнение на устройстве.
- [ ] Замеры по методологии NFS `docs/measuring.md`; тепловые лимиты
      телефона (нужен прогон на устройстве).

## CI (GitHub Actions)

`.github/workflows/build.yml` — обязательный проверочный контур (в песочнице
нет NDK; все проверки компиляции идут на раннерах GitHub):

- джоба **`checks`**: `sha256sum -c patches/SHA256SUMS`, `bash -n`, `py_compile`,
  `node --check`, чистое применение **всех 15 патчей** к SDK @ `678f3ff2`;
- джоба **`android-compile`**: `scripts/prepare-sdk.sh --headers-only`, затем
  NDK-clang++ (`aarch64-linux-android29`, `-std=c++23 -fsyntax-only`) по 16 TU:
  7 `android/native/*` + `src/minininjas_gpu_android.cpp`,
  `src/minininjas_gpu.cpp` (режим `MINININJAS_X360_VULKAN`),
  `src/minininjas_nativo_destinos.cpp`, `src/minininjas_shaders.cpp`,
  `shaders/ds_shader_library.cpp`, `src/minininjas_coroutines.cpp`,
  `src/minininjas_native.cpp`, `src/minininjas_worker_barrier.cpp`
  (флаги `MINININJAS_ANDROID=1`, `MINININJAS_DEKO3D=0`, `MINININJAS_X360_VULKAN=1`);
  ошибки выгружаются `::error::`-аннотациями,
  полный лог — артефакт `compile-log`.
- генерируемый `minininjas_pch.h` в CI заменён стабом `tools/ci/minininjas_pch.h`
  (только compile-check; в сборку APK не попадает).

Итерации до зелёного статуса проводились по аннотациям ошибок раннера
(полные логи Actions из песочницы недоступны). Статус: **зелёный
(2026-12-07, run 47748338912)**.

## Контроль качества

| Проверка | Статус |
|----------|--------|
| `sha256sum -c patches/SHA256SUMS` (25 патчей) | ✅ |
| Применение 25 патчей к чистому SDK @ `678f3ff2` (цикл prepare-sdk) | ✅ |
| `bash -n scripts/*.sh` | ✅ |
| `python3 -m py_compile android/tools/build_apk.py tools/*.py` | ✅ |
| `node --check tools/perf/*.cjs` | ✅ |
| Компиляция `src/minininjas_gpu_android.cpp` против заголовков патченого SDK (zig c++ / libc++, C++23) | ✅ объект собран |
| NDK-компиляция Android-слоя (CI, 16 TU, NDK 27.3) | ✅ run 47749679357 (гибрид + линк-цели) |
| Устройство | ⏳ |
