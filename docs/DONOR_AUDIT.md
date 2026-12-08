# Аудит доноров — Mini Ninjas (Xbox 360) → Android (Vulkan)

**Дата:** 2026-12-06
**Область:** аудит исходного кода, лицензий, зависимостей и статуса реализации
каждого донорского репозитория из технического задания проекта, а также
оригинального исполняемого файла игры.
**Правило проекта:** крупная реализация не начинается, пока этот аудит не
завершён и не согласована стратегия интеграции (раздел 7). Если подсистему
нельзя переиспользовать, техническая причина указана до того, как предложена
замена.

Все доноры были клонированы и изучены на точных коммитах, указанных ниже.

---

## 1. Инвентаризация доноров

| # | Донор | URL | Коммит (аудит) | Лицензия (верхний уровень) | Роль в проекте |
|---|-------|-----|----------------|----------------------------|----------------|
| 1 | Mini Ninjas NX | https://github.com/infriker/mini-ninjas-nx | `7c83f0017fd16d79a1ef347b2d08d9243f8bddc9` (2026-11-05, v1.0.8) | **GPL-3.0** (код адаптации) + `LICENSES/` для всех третьих сторон | Основная рекомпиляция игры: игровая логика Mini Ninjas, манифест codegen, библиотека шейдеров, оптимизации CPU/GPU |
| 2 | nxnative-android | https://github.com/RogelioLB/nxnative-android | `d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d` (2026-10-29) | **MIT** (seedds, 2026); построен на d2r-mobile (MIT) и шейдерном трансляторе Ryujinx (MIT) | Android-платформа: жизненный цикл, ввод, аудио, видео, ФС, потоки, упаковка APK |
| 3 | NativeXRenderer | https://github.com/ElGuslml/NativeXRenderer | `6af3de0779f7c033d62c7b50009d2f0d17c7b415` (2026-11-27, D188) | **MIT** (Gustavo Garcia, 2026) + уведомления третьих сторон | Архитектура нативного Vulkan-рендера, совместимого с ReXGlue (уровень перехвата D3D), работа с состоянием Xenos, GPU-оптимизации |
| 4 | NFSMW-NX | https://github.com/StevensND/nfsmw-nx | `900e8bdcb73467922da3cb66593d619640de115b` (2026-11-27) | **GPL-3.0** (app/docs), **BSD-3-Clause** (вендоренный `sdk/`), **MIT** (`shaders/XenosRecomp`, `mesa/`) | Референсы рендеринга Xenos и оптимизаций: Vulkan-читатель PM4-кольца, кэши render-target/texture/pipeline, трансляция шейдеров |
| 5 | Оригинальный исполняемый файл игры | Google Drive `1tEBDxrMZL8MSgCSqCDxJOQsSCSvZAEfY` | `default.xex`, 7 712 768 байт, MD5 `45b080cfa7d75e7febc51a604b3c898f` (метаданные Drive, 2026-12-06) | **Проприетарный** — IO Interactive / Square Enix; не подлежит распространению | Пользовательский вход статической рекомпиляции (Title ID 534307E4) |

Четыре репозитория — независимые проекты с разными целевыми платформами
(Switch, Android-Switch, ПК, Switch). Ни один из них не является Android-портом
Mini Ninjas. Их сочетает стратегия интеграции из раздела 7.

---

## 2. Mini Ninjas NX (основная рекомпиляция игры)

**Коммит:** `7c83f0017fd16d79a1ef347b2d08d9243f8bddc9`
**Лицензия:** GPL-3.0 (`LICENSE`), условия третьих сторон воспроизведены в
`LICENSES/` (ReXGlue SDK — BSD-3-Clause, XenosRecomp — MIT, линия
dantes-inferno-nx — GPL-3.0, FFmpeg/libmspack — LGPL-2.1, зависимости
MIT/BSD/BSL/Apache/zlib, уведомления devkitPro libnx/deko3d/GCC runtime).

### Что это

Нативный порт Xbox 360-версии Mini Ninjas на Nintendo Switch. Код игры
(PowerPC) статически рекомпилируется в AArch64 средствами ReXGlue; рендеринг —
игровой читатель PM4-команд поверх **deko3d** (GPU-API, эксклюзивный для
Switch). Статус: **выпущен v1.0.8**, почти стабильные 30 FPS на консоли; самый
полный и точно соответствующий игре донор. Единственный донор, содержащий
логику, специфичную для Mini Ninjas.

### Переиспользуемые файлы и компоненты

| Компонент | Файлы | Примечания |
|-----------|-------|------------|
| Манифест codegen (игровые таблицы функций) | `minininjas.toml` | ~80 объявленных входов/размеров функций для поддерживаемого XEX; вход для `rexglue codegen` |
| Конвейер codegen | `scripts/generate.sh`, `scripts/prepare-sdk.sh`, `scripts/build-host.sh`, `scripts/build-switch.sh`, `scripts/assemble.sh` | Проверяет SHA-256 `default.xex`, генерирует трансляцию, применяет корутинный патч и оптимизирующий проход «защищённые helper/прямые вызовы» |
| GPU-командный процессор (игровая логика) | `src/minininjas_gpu.cpp` / `.h` (43 КБ), `src/minininjas_gpu_hotpath.h` | Адаптирует читатель кольца dantes-inferno-nx к реальному PM4-потоку Mini Ninjas: ожидания, на которые блокируется D3D игры, размещение resolve, режим регионов/полного кадра, размеры MSAA, depth bias. Верхняя часть (декод команд, сопоставление шейдеров) переносима; нижняя (бэкенд deko3d) — нет (см. §6) |
| Библиотека шейдеров и идентификация | `src/minininjas_shaders.cpp` / `.h`, `shaders/ds_shader_library.cpp` / `.h`, `src/shader_microcode_match.h` | Читатель контейнеров `.dslib`; трёхшаговая идентификация шейдеров (адрес хука создания → отпечаток пропатченного микро-кода → сопоставление с маской fetch-инструкций) для вершинных шейдеров, пропатченных XDK, — знания об игре, которые больше нигде не получить |
| Вручную пропатченные игровые шейдеры | `src/minininjas_foliage_spirv.h`, `src/minininjas_water_spirv.h`, `src/minininjas_spirv_input.h` | Упрощение прозрачности травы и исправление рефракции полного кадра как SPIR-V-патчи с тестами (`tools/test_foliage_shader.*`) |
| Оптимизации CPU | `tools/perf/optimize_codegen.cjs`, `tools/perf/localize_regs.cjs`, `tools/perf/local_regs.json`, `tools/perf/verify_link.py`, `tools/perf/NOTICE` | Проход «защищённые helper/прямые вызовы» и хуки локализации регистров на сгенерированном коде; архитектурно-независимые (работают на любой AArch64-цели) |
| Мост корутин | `src/minininjas_coroutines.cpp` / `.h`, `tools/patch_coroutines.py` | Переходы гостевых корутин мостятся в рантайм; 6 проверяемых точек патча в сгенерированной трансляции |
| Исправления рантайма и хелперы | `src/minininjas_native.cpp` (конечные точки цикла XMA, время жизни аудио-клиента, позиции буферов), `src/minininjas_worker_barrier.cpp`, `src/minininjas_frame_limiter.h`, `src/minininjas_full_frame.h`, `src/switch_heap.cpp` | Исправления времени жизни аудио-клиента и XMA — поведение игры, не зависящее от ОС; лимитер кадров цепляется на команду Swap |
| Патчи SDK | `patches/*.patch` (12, контрольные суммы в `patches/SHA256SUMS`) | Патчи к закреплённому SDK (см. ниже): время жизни/воспроизведение аудио, depth bias, частичный submit, пропускная способность target-ов, размеры MSAA, стековый сэмплер, логирование, удаление профайлера |
| Сборка/тесты | `tools/Dockerfile`, `tools/switch-devkitA64.cmake`, `tools/test_gpu_*.py`, тесты в `tools/perf/` | CPU-тесты логики clear/snapshot и защит шейдеров; Docker-пин для воспроизводимой сборки |
| Браузерный инсталлятор | `installer/` (GPL-3.0) | Локальная упаковка ISO/XEX в браузере; линия от nfsmw-nx-installer / F.E.A.R. NX / project8-sw |

**Закреплённая зависимость:** `nx-mod/rexglue-sdk-nx` @
`678f3ff20ef4229b2653410da7e8328973b2f081` (Switch-форк ReXGlue; BSD-3-Clause;
включает транслятор шейдеров из Xenia, трансляцию на базе XenosRecomp,
рендерер deko3d) с 12 патчами выше. Сабмодули: FFmpeg, libmspack, fmt, spdlog,
SIMDe, ImGui, toml++, inja, o1heap, aes_128, xxHash, CLI11, utfcpp, sdl3,
заголовки Vulkan/VMA, SPIRV-Tools/Headers, glslang (все закреплены SDK).

### Проблемы совместимости

1. **Рендерер deko3d эксклюзивен для Switch.** Бэкенд `minininjas_gpu.cpp` и
   весь путь `rexglue_switch_add_deko3d` не работают на Android. Декод команд и
   игровое поведение остаются; бэкенд должен стать Vulkan.
2. **Закреплённый форк SDK (`nx-mod/rexglue-sdk-nx`) нацелен на Horizon OS**
   (libnx, NRO, сервисы апплета). Его платформенный слой нужно заменить
   Android-слоем; ядро/рантайм Xbox 360, codegen, аудио XMA и слои памяти
   переносятся как есть (переносимый C++).
3. **Сгенерированная трансляция не в репозитории** и должна регенерироваться из
   пользовательского XEX (SHA-256
   `2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`,
   Title ID 534307E4 — единственная поддерживаемая ревизия). Релизный пакет
   шейдеров `minininjas_shaders.dslib` (SHA-256
   `9f9f3a51fce53fa3989099b1a3cb9cbdfc6141b80c215511979479a4fb5938cb`)
   распространяется отдельно и содержит оригинальные байты игровых шейдеров —
   он должен оставаться внешним или собираться заново из данных игры
   пользователя.
4. Специфичное для Switch поведение системы (лимиты отображений памяти,
   приоритеты потоков, память апплета) уже абстрагировано в SDK; Android-слой
   должен выполнять те же контракты рантайма.

### Требования лицензии

- Адаптированный/производный код этого репозитория — **GPL-3.0**: combined
  Android-порт должен распространяться под GPL-3.0-или-позднее с полным
  соответствующим исходным кодом.
- Сохранять тексты `LICENSES/` и цепочку атрибуций `NOTICE` (линия
  dantes-inferno-nx → ds2-nx → nfsmw-nx; ReXGlue/Xenia; XenosRecomp; devkitPro).
- LGPL-2.1 (FFmpeg, libmspack): разрешать перелинковку/замену библиотек;
  предоставлять изменённые исходники (шаблон — `docs/RELINKING.md`).
- Код игры, исполняемый файл и ассеты **не** покрыты ни одной из этих лицензий
  и никогда не должны коммититься или распространяться.

---

## 3. nxnative-android (нативная Android-платформа)

**Коммит:** `d23d7a31080cbb82c2bb1c2c34098b27fd6ba83d`
**Лицензия:** MIT (Copyright 2026 seedds). Сторонние компоненты сохраняют
собственные лицензии (`dm/third_party/README.md`): шейдерный транслятор Ryujinx
(MIT), libvpx (BSD), stb_vorbis (MIT), Vulkan-Headers (Apache-2.0/MIT), NVIDIA
FLIP (BSD-3), bcdec (MIT), линия d2r-mobile (MIT), алгоритм раскладки текстур
deko3d (zlib).

### Что это

Форк seedds/nxnative, запускающий игры **Nintendo Switch** нативно на Android:
собственный AArch64-код игры переписывается только там, где требуется хост, а
GPU-API NVN проигрывается поверх Vulkan. Статус: **работает и играбельно**
(SMB Wonder ~30 fps на Snapdragon 695; запущено 4 тайтла). Внимание на модель
гостя: Switch NSO/NVN — **не** Xbox 360. К нам переносится *хостовая* часть.

### Переиспользуемые файлы и компоненты

| Компонент | Файлы | Примечания |
|-----------|-------|------------|
| Android front end / жизненный цикл | `dm/android/front_android.c` (610 строк), `dm/android/loader.c`, `dm/android/apk/` (манифест, ресурсы) | NativeActivity, Vulkan-окно, горячее подключение геймпада, логи в logcat + файл, пути на игру, раскладка бэкапов сейвов, персистентность pipeline-кэша на паузе |
| Java UI | `dm/android/java/org/nxnative/android/Launcher.java`, `Gamepad.java` | Экраны лаунчера/настроек, сенсорный геймпад (раскладки 2D/3D/Tap), программная клавиатура, счётчик FPS; упаковывается в `classes.dex` |
| Платформенные сервисы | `dm/android/plat_android.c` (412 строк), `dm/android/compat/` | Потоки, слоты потоков через x18 + теневой стек вызовов, заглушки Darwin-интерфейсов; паттерны потоков/ФС адаптируются напрямую |
| Аудио | `dm/android/coreaudio_aaudio.c` | Выход AAudio (99 строк); ложится на аудио-сток ReXGlue (декод XMA остаётся в SDK) |
| Видео | `dm/android/media_android.c` (293 строки) | MediaCodec H.264 + AAC → AImageReader YUV/NV12/RGBA; переиспользуемо для катсцен Mini Ninjas (WMV/XMV), когда появятся декодированные кадры |
| Гаптика | `dm/android/haptics_android.c` | Вибрация геймпада/телефона (USAGE_GAME), env-переменные силы |
| Инструменты сборки APK | `dm/android/tools/build_apk.py`, `scripts/build_android_from_nsp.py` (структура), `scripts/nxnative_android.py` (паттерн десктоп-приложения) | Подпись debug-ключом, упаковка нескольких хостов, сценарии установки через adb; конвейер упаковки адаптируется к «упаковать XEX + ассеты» вместо NSP |
| Android-исправления SPIR-V | `dm/android/tools/spv_android.py`, `spv_build.py` | Переделка на descriptor set на стадию, удаление fragment-shader-interlock, вариант глубины `-1..1` (`.z.spv`), повторная трансляция целочисленных входов, слияние вершин A+B — тот же класс исправлений, который Android-драйверам нужен для любого транслированного шейдера |
| Операционные паттерны Vulkan | `dm/android/gfx_vk.c`, `gfx_vk_draw.inc` (**только референс**, см. ниже) | Асинхронная пакетная отправка (staging/arena/descriptor-пулы на пакет, поток завершения по порядку, запись назад только изменённых GPU байтов), кэш пайплайнов на диск, CPU-декод BC-текстур (`dm/third_party/bcdec`), эмуляция transform feedback без `VK_EXT_transform_feedback`, обработка особенностей форматов Adreno (`tests/t_vkfmt.c`) |
| Тесты | `dm/android/tests/` (`t_vkfmt.c`, `t_audio.c`, `t_media.c`, harness-ы в духе `selftest_nso.py`) | Паттерны проверки на устройстве |

### Проблемы совместимости

1. **Расхождение GPU-API гостя — `gfx_vk.c`/`gfx_vk_draw.inc` не смогут для нас
   рисовать.** Они проигрывают состояние **NVN (Maxwell)**; наша игра говорит на
   **Xenos (наследие R500)** PM4. ISA шейдеров различается (Maxwell против
   микро-кода Xenos). Техническая причина непереиспользования слоя отрисовки:
   совершенно разные командные модели, регистры состояния, форматы текстур и
   вход трансляции шейдеров. Мы берём *паттерны* Vulkan и его SPIR-V-фиксы,
   а не логику проигрывания.
2. **Расхождение гостевого ядра.** `dm/host/*` подменяет syscall-ы и сервисы
   Horizon; наш контракт рантайма — ядро Xbox 360 от ReXGlue (xboxkrnl/XAM).
   Переносится только общая платформенная обвязка.
3. **Трюк со слотами потоков через x18 специфичен для Android и
   переиспользуем** (Linux arm64 сохраняет x18), но кодогенератор, выдающий
   `mov xN, x18`, нацелен на переписывание NSO (`patch_nso.py`), а не на вывод
   ReXGlue (PPC→C++). Код ReXGlue использует обычные C++-потоки, поэтому нужен
   только платформенный слой потоков.
4. Валидация на одном GPU (Adreno 619) — различия драйверов Mali/Adreno всё
   ещё требуют тестирования.

### Требования лицензии

- MIT: сохранять уведомление об авторских правах и текст разрешения в
  копиях/существенных частях. Совместимо с комбинацией под GPL-3.0.
- Лицензия транслятора Ryujinx (MIT) и прочих `dm/third_party` должна быть
  воспроизведена, если эти компоненты берутся.
- Игровой контент в репозиторий не входит; сохранить это правило.

---

## 4. NativeXRenderer (Vulkan-рендерер, совместимый с ReXGlue)

**Коммит:** `6af3de0779f7c033d62c7b50009d2f0d17c7b415`
**Лицензия:** MIT (Copyright 2026 Gustavo Garcia). Уведомления третьих сторон —
в `THIRD_PARTY_NOTICES.md`: DiligentCore (Apache-2.0, git-сабмодуль + локальные
патчи в `diligent_patches/`), SPIRV-Cross (Apache-2.0), volk (MIT), NVIDIA
NGX/DLSS (проприетарный, опционально), AMD FSR1/CAS + FidelityFX SDK (MIT),
NVIDIA NIS (MIT), XeGTAO (MIT), SMAA (MIT-подобная), King Kong Recompiled
(MIT), ветка `recomp` ReXGlue SDK (BSD-3-Clause).

### Что это

Нативный рендерер для игр, рекомпилированных ReXGlue, с Xbox 360. Вместо
проигрывания PM4 он перехватывает точки входа Direct3D XDK игры
(`REX_HOOK_RAW`), восстанавливает GPU-состояние из D3D-устройства (тень
регистров, fetch-константы, поверхности) и записывает хостовые draw-вызовы на
**DiligentCore/Vulkan**, оставляя командный процессор SDK в режиме только
синхронизации (fences, vblank, ожидания). Статус: **продакшен для POTCAWE**
(рендерер по умолчанию с 2026-10-15, экономия 38–56 % GPU против пути Xenos,
часовые сессии); фазы 1–4 завершены, темпоральные техники в работе. Его
`docs/xdk-d3d-reference.md` и `docs/architecture.md` сами по себе ценны как
документация состояния Xenos/XDK.

### Переиспользуемые файлы и компоненты

| Компонент | Файлы | Примечания |
|-----------|-------|------------|
| Трекинг состояния Xenos/XDK и запись отрисовки | `src/state.cpp/.h`, `src/draw.cpp/.h`, `src/renderer.cpp` (~6,5 тыс. строк) | Вывод пайплайна из регистров, работа с константами/fetch; эталонная модель состояния D3D-устройства XDK |
| Управление render target-ами | `src/targets.cpp/.h`, `src/blit.cpp` | Render target-ы как хостовые текстуры вместо EDRAM, элиминация resolve, правила алиасинга |
| Работа с гостевыми текстурами | `src/guest_textures.cpp`, `src/textures.cpp` | Декод/загрузка текстур из гостевой памяти (untiling, форматы) |
| Патчинг SPIR-V | `src/spirv_patch.cpp` (677 строк) | Пост-трансляционные SPIR-V-фиксы для капризов драйверов — дополняет `spv_android.py` из nxnative-android |
| Пайплайны и кэширование | `src/pipelines.cpp/.h`, `src/pipeline_list.cpp` | Вывод состояния пайплайна и дизайн персистентного кэша |
| Инструменты ввода в строй | `src/trace.cpp`, `src/observer.cpp` | Методология trace/verify: подсчёт D3D-вызовов, восстановление состояния каждого draw и сверка с командным процессором — самый безопасный способ валидировать новую игру/бэкенд |
| GPU-техники | `src/ao.cpp` (XeGTAO), `src/aa.cpp` (SMAA/FXAA/DLAA), `src/upscaler.cpp`, `src/fsr.cpp`, `src/scaling.cpp` (FSR1/NIS), `src/framegen.cpp` | Опциональная постобработка; FSR1/NIS/CAS/XeGTAO/SMAA — MIT и дружелюбны к Android |
| Руководство по интеграции | `docs/integrating-a-game.md`, `docs/plan.md`, `docs/decisions.md` | Как профилировать игру: файл хуков + таблица профиля; игрового кода в репозитории нет |

### Проблемы совместимости

1. **Уровень перехвата иной, чем у нашего игрового кода.** Сохраняемая логика
   Mini Ninjas NX читает **PM4-кольцо**; NativeXRenderer перехватывает **точки
   входа D3D**. Нужно выбрать одну архитектуру (см. §7); смешивание удваивает
   учёт состояния. Ценность здесь — в основном референс + переносимый код
   трекинга состояния.
2. **Расхождение форков SDK.** Требуется ветка `recomp` ElGuslml/rexglue-sdk
   (изменения SDK 26–33) и её патчи DiligentCore. Mini Ninjas NX закрепляет
   `nx-mod/rexglue-sdk-nx`. Это разные форки ReXGlue; код из NativeXRenderer
   нужно сверять с тем форком, на котором мы остановимся.
3. **Ориентация на десктоп.** Предположения Windows/Linux (копирование `.dll`,
   загрузка DLSS, present эпохи HWND). DiligentCore *может* таргетить
   Android/Vulkan, но апстримом не проверено; DLSS/FSR3.1 framegen на мобильных
   нежизнеспособны. Использование DiligentCore на Android добавит большую
   зависимость против лаконичного Vulkan-бэкенда (в духе nfsmw-nx) —
   стоимость/выгода в §7.
4. Механизм слабых хуков `REX_HOOK_RAW` должен существовать в выбранном форке
   SDK.

### Требования лицензии

- MIT на собственный код — совместимо с GPL-3.0.
- DiligentCore Apache-2.0: уведомление + описание изменений; уведомления его
   SPIRV-Cross (Apache-2.0) и volk (MIT) следуют вместе с ним.
- NVIDIA DLSS/NGX — проприетарный и Windows-ориентированный — **исключить** из
   Android-сборки; при желании апскейла оставить MIT FSR1/NIS/CAS.
- Производный от King Kong Recompiled камера-код (MIT) требует уведомления при
  адаптации.

---

## 5. NFSMW-NX (референсы рендеринга Xenos и оптимизаций)

**Коммит:** `900e8bdcb73467922da3cb66593d619640de115b`
**Лицензия:** смешанная и явно структурированная для переиспользования
(`THIRD_PARTY_NOTICES.md`):
- `app/`, `docs/`, инструменты: **GPL-3.0** (от NFSMW-Recompiled, GPL-3.0)
- `sdk/` (на базе ReXGlue SDK v0.10.0, включая слой Horizon и Vulkan-рендерер):
  **BSD-3-Clause** — «чтобы их могли переиспользовать другие порты»
- `shaders/XenosRecomp`: **MIT** (hedge-dev XenosRecomp); `mesa/`: **MIT**
- Библиотеки: LGPL FFmpeg (конфиг только с WMV3) и libmspack с
  предоставленными изменёнными копиями; glslang/SPIRV-Tools/Headers, VMA, fmt,
  spdlog, xxHash, SIMDe, toml++, ImGui, o1heap, utfcpp, CLI11, aes_128
  (MIT/BSD/Apache); libnx (ISC).

### Что это

Нативный порт Xbox 360 NFS Most Wanted (2005) на Switch — та же архитектура
статической рекомпиляции ReXGlue, что и у Mini Ninjas NX. Эмуляция Xenos была
слишком медленной (2 FPS в гонках), поэтому проект поставляет **нативный
Vulkan-рендерер, читающий PM4-кольцо игры напрямую** (Mesa NVK на Switch),
30 FPS на штатных частотах. Статус: **выпущен**, мульти-издания, активная
разработка. Его `docs/` (особенно `native-renderer.md`,
`porting-another-game.md`, `shaders.md`, `performance-history.md`) — лучшее
письменное руководство о том, какие части этой архитектуры переносятся на
другую игру, в том числе на нашу.

### Переиспользуемые файлы и компоненты

| Компонент | Файлы | Примечания |
|-----------|-------|------------|
| Vulkan-командный процессор Xenos | `sdk/src/graphics/vulkan/` (~21 тыс. строк) + `sdk/include/rex/graphics/vulkan/` | command_processor, render_target_cache (без EDRAM, resolve-swap), texture_cache (загрузка с untiling), pipeline_cache (прекомпиляция при старте), deferred_command_buffer, shared_memory, primitive_processor. **BSD-3-Clause** |
| Переносимое ядро SDK | `sdk/src/codegen/` (включая опцию `share_registers`), `sdk/src/audio/` (декодер XMA, `xma_context`, абстракция аудио-драйвера), `sdk/src/kernel/`, `sdk/src/filesystem/`, `sdk/src/memory/` | Рантайм ReXGlue v0.10.0 аккуратным вендоренным деревом — практичная основа для сборки под Android; `share_registers` — CPU-выгода, которую рекомендуют доки |
| Игровой слой нативного читателя кольца | `app/src/nfsmw_nativo_*` (~26 тыс. строк: `destinos` = target-ы 6,2 тыс., `dibujos` = draw-ы 13 тыс., `sistema` = система 4,9 тыс., `ganchos` = хуки, `texturas_pool`, `vertices_dedupe`), `app/src/nfsmw_d3d_trace.cpp` (790 строк), `app/src/nfsmw_d3d_registros_nativo.cpp` | GPL-3.0. Паттерн, который донорские доки велят переиспользовать: читатель кольца + трекинг GPU-состояния + запись каждого draw + идентификация шейдеров парой хук+кольцо + pacing `WAIT_REG_MEM`/SCRATCH. Адреса NFSMW и знание её render pass-ов копировать **нельзя** |
| Конвейер шейдеров | `shaders/XenosRecomp/` (микро-код Xenos→HLSL, MIT), упаковщики `shaders/nfsmw_*` (GPL-3.0), `shaders/wasm/dxc_web.cpp` | Конвейер XenosRecomp (MIT) + DXC → SPIR-V; формат библиотеки контейнеров/отпечатков (`.nfsp`) параллелит `.dslib` Mini Ninjas |
| Инструменты закрытия пробелов | `tools/huecos.py`, `app/huecos.toml` | Объявление нетранслированных кусков/расщеплённых функций кодогенератору — нужно любому новому XEX |
| Оптимизации (с числами в доках) | `docs/performance-history.md`, `docs/toolchain.md`, `docs/measuring.md` | Прямые вызовы + LTO + PGO + упорядочивание функций; усмирение busy-wait; ring-поток без аллокаций; ZCULL/early-Z; отказ от strip-рендеринга EDRAM; выборочный read-back (только 64×64 для экспозиции — срез 98 % стоимости); 3-слотовая конвейеризация кадров со своим upload/read-back; resolve-swap без копирования |
| Референс платформенного слоя | `sdk/src/core/platform/`, `sdk/src/ui/vulkan/` (presenter, mem_alloc, submission_tracker) | Показывает, что должен предоставлять платформенный слой ReXGlue: зеркала памяти, обработка падений, приоритеты потоков, презентация (режим IMMEDIATE) |

### Проблемы совместимости

1. **Расхождение целевого GPU/драйвера.** Его Vulkan-путь заточен под Mesa NVK
   на Horizon (например, масштааб времени NVK 1,627). Android использует
   вендорские драйверы (Adreno/Mali) с другими капризами — применим опыт
   `spv_android.py` и `t_vkfmt.c` из nxnative-android; ожидайте правок под
   конкретные драйверы.
2. **Слой Horizon в `sdk/` эксклюзивен для Switch** (libnx). Мы берём
   BSD-3-ядро vulkan/codegen/audio/kernel и заменяем `platform/` + `ui/` на
   Android.
3. **`app/src/*` под GPL-3.0 и пропитан NFSMW.** Переиспользуем архитектуру и
   общие алгоритмы под GPL; не копировать адреса игры, знание render pass-ов
   или игровой клей с испанскими именами дословно в не-GPL-код.
4. Конфиг FFmpeg под WMV3 специфичен для Switch/AArch64-Horizon
   (`config_switch_aarch64.h`); катсценам Mini Ninjas нужна перенастройка под
   Android (обязательства LGPL не меняются).
5. Собран против чистой линии ReXGlue **v0.10.0**; Mini Ninjas NX закрепляет
   форк nx-mod в более поздней точке с 12 патчами. Сверить до смешивания.

### Требования лицензии

- GPL-3.0 для всего производного от `app/`, кодовой документации и
  инструментов → наша combined-работа всё равно GPL-3.0 (Mini Ninjas NX), так
  что совместимо.
- Уведомления BSD-3-Clause для `sdk/` (атрибуция ReXGlue + Xenia).
- Уведомление MIT для производной от XenosRecomp трансляции шейдеров.
- Уведомления Mesa, если бы взялся код из `mesa/` (на Android не планируется —
  у телефона свой Vulkan-драйвер).

---

## 6. Оригинальный исполняемый файл игры (Google Drive)

- **Файл:** `default.xex`, ID `1tEBDxrMZL8MSgCSqCDxJOQsSCSvZAEfY`
- **Метаданные:** 7 712 768 байт; MD5 `45b080cfa7d75e7febc51a604b3c898f`;
  создан 2026-12-05, изменён 2026-12-06.
- **Роль:** вход статической рекомпиляции. Mini Ninjas NX поддерживает ровно
  одну ревизию: SHA-256
  `2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`,
  Title ID **534307E4**. `scripts/generate.sh` жёстко проверяет этот хэш до
  codegen. Файл должен быть сверен с ним на этапе сборки (SHA-256 здесь ещё не
  проверен; конвейер сборки выполняет эту проверку первым шагом).
- **Право:** проприетарный код игры (IO Interactive / Square Enix). Никогда не
  коммитить, никогда не распространять, никогда не распространять
  сгенерированный код, ассеты игры или релизный пакет шейдеров. Считать
  локальным пользовательским входом сборки (`assets/game/default.xex` в
  раскладке сборки Mini Ninjas NX).

---

## 7. Сводка сквозных проблем совместимости

| Подсистема | Нельзя использовать как есть | Техническая причина | Источник замены |
|------------|------------------------------|---------------------|-----------------|
| Рендерер deko3d (mini-ninjas-nx, nx-mod SDK) | да | deko3d — GPU-API, эксклюзивный для Nintendo Switch; реализации для Android не существует | Vulkan-бэкенд по модели nfsmw-nx `sdk/src/graphics/vulkan` + паттерны `app/src/nfsmw_nativo_*` |
| Проигрывание NVN (`nxnative-android/gfx_vk*`) | да | Модель команд/состояния/шейдеров NVN (Maxwell) ≠ PM4 Xenos / микро-код Xenos | Не нужно: наша отрисовка приходит со стороны Xenos |
| Платформенный слой Horizon (nx-mod SDK, platform nfsmw-nx `sdk`) | да | syscall-ы libnx/Horizon (лимиты отображений памяти, апплет, NRO) | nxnative-android `plat_android.c` / `front_android.c` / AAudio / MediaCodec / гаптика, адаптированные под контракты платформы ReXGlue |
| Предположения планировщика потоков Switch | в основном | Модель приоритетов Horizon ≠ Linux/Android CFS; трюк x18 для вывода ReXGlue (C++) не нужен | Стандартные pthreads; усмирение busy-wait из доков nfsmw-nx |
| DLSS / FSR3.1 framegen (NativeXRenderer) | да | Windows-DLL, только NVIDIA RTX, нет мобильного пути | Опционально только MIT FSR1/NIS/CAS |
| Настройка под Mesa NVK (nfsmw-nx) | частично | Вендорские Android-драйверы различаются форматами/лимитами дескрипторов/таймингами | Применить находки nxnative-android по Adreno; держать драйверо-независимые пути |
| Форки ReXGlue SDK (nx-mod против ElGuslml `recomp` против чистого v0.10.0) | нужно свести | Разные форки; патчи Mini Ninjas закрепляют nx-mod @ `678f3ff2` | Стандартизироваться на nx-mod + патчах mini-ninjas; переносить идеи NativeXRenderer, а не его зависимость от SDK |
| Игровая логика, манифест codegen, идентификация шейдеров, корутины, аудио-фиксы (mini-ninjas-nx) | **переиспользуем** | — | — |
| Трансляция шейдеров XenosRecomp (MIT) | **переиспользуем** | — | через nfsmw-nx `shaders/XenosRecomp` или релизный конвейер mini-ninjas-nx |
| Android-платформа и упаковка (nxnative-android) | **переиспользуем** | — | — |
| Трекинг состояния Xenos/дизайн кэшей render-target/texture (NativeXRenderer, nfsmw-nx) | **переиспользуем (адаптированно)** | — | — |

## 8. Требования лицензии (сводно)

1. **Combined-порт — GPL-3.0** (производные от Mini Ninjas NX и слоя app
   NFSMW-NX). Распространять полный соответствующий исходный код; сохранять
   уведомления GPL.
2. **BSD-3-Clause** (ReXGlue SDK/Xenia, `sdk/` nfsmw-nx): воспроизводить
   авторские права, условия и отказ от гарантий в исходниках и бинарных
   дистрибутивах.
3. **MIT / BSL / ISC / zlib** (nxnative-android, NativeXRenderer, XenosRecomp,
   fmt, spdlog, SIMDe, ImGui, toml++, inja, o1heap, aes_128, utfcpp, libnx…):
   сохранять тексты уведомлений; проще всего — консолидированная папка
   `LICENSES/` по образцу mini-ninjas-nx.
4. **LGPL-2.1** (FFmpeg, libmspack): разрешать пользователю
   замену/перелинковку этих библиотек; предоставлять изменённые исходники
   (шаблон — mini-ninjas-nx `docs/RELINKING.md`).
5. **Apache-2.0** (SPIRV-Tools, SPIRV-Cross если берётся, DiligentCore если
   берётся): NOTICE + заявления об изменениях.
6. **Исключить проприетарные/Windows-компоненты** из Android-сборки: NVIDIA
   DLSS/NGX, бинарники DLSS runtime.
7. **Игровой контент** (`default.xex`, `scenes/`, `movies/`, байты игровых
   шейдеров, релизный пакет `.dslib`): никогда не распространять; поставляется
   пользователем; сгенерированный код — приватный артефакт сборки.
8. Дисклеймеры товарных знаков (Mini Ninjas, Xbox, Nintendo, Android/Google) —
   как у доноров.

## 9. Журнал происхождения (пополняемый)

Соглашение: каждый файл, адаптированный из донора, несёт заголовок с именем
донора, его коммитом и лицензией; эта таблица — сводка на уровне подсистем.
Файловые записи ведутся в `android/README.md` (платформенный слой) и в
заголовках файлов; журнал фаз — в `docs/INTEGRATION.md`.

| Подсистема (планируемая) | Проект-источник | Коммит | Лицензия |
|--------------------------|-----------------|--------|----------|
| Игровая логика, манифест `minininjas.toml`, корутинный патч, нативные хелперы, идентификация шейдеров | mini-ninjas-nx | `7c83f001` | GPL-3.0 |
| Конвейер codegen (`generate.sh`, perf-проходы) | mini-ninjas-nx (инструменты от линии dantes-inferno-nx) | `7c83f001` | GPL-3.0 |
| Патчи SDK (аудио, depth bias, MSAA, submit) | mini-ninjas-nx → nx-mod/rexglue-sdk-nx `678f3ff2` | `7c83f001` | Патчи GPL-3.0 / SDK BSD-3 |
| Гостевой рантайм (kernel/XAM/XMA/память/codegen) | ReXGlue SDK через `sdk/` nfsmw-nx и форк nx-mod | `900e8bd` / `678f3ff2` | BSD-3-Clause |
| Android-жизненный цикл/front end, Java-лаунчер и геймпад | nxnative-android | `d23d7a3` | MIT |
| Android-потоки, связка с ФС, compat-заголовки | nxnative-android | `d23d7a3` | MIT |
| Аудиовыход (AAudio), декод видео (MediaCodec), гаптика | nxnative-android | `d23d7a3` | MIT |
| Упаковка APK и инструменты установки | nxnative-android | `d23d7a3` | MIT |
| Android-фиксы SPIR-V | nxnative-android (`spv_android.py`) | `d23d7a3` | MIT |
| Vulkan-командный процессор Xenos, кэши render-target/texture/pipeline | `sdk/src/graphics/vulkan` nfsmw-nx (адаптированно) | `900e8bd` | BSD-3-Clause |
| Архитектура записи отрисовки читателем кольца | `app/src/nfsmw_nativo_*` nfsmw-nx (паттерн) + `minininjas_gpu.cpp` mini-ninjas-nx (игровой декод) | `900e8bd` / `7c83f001` | GPL-3.0 |
| Трансляция шейдеров (микро-код Xenos → HLSL → SPIR-V) | XenosRecomp через `shaders/XenosRecomp` nfsmw-nx | `900e8bd` | MIT |
| Формат библиотеки шейдеров и отпечатки (`.dslib`) | mini-ninjas-nx `shaders/ds_shader_library.*` | `7c83f001` | GPL-3.0 |
| Методология трекинга состояния / observer / trace | NativeXRenderer (`state`, `observer`, `trace`, доки) | `6af3de0` | MIT |
| Референс пост-патчинга SPIR-V | NativeXRenderer `spirv_patch.cpp` | `6af3de0` | MIT |
| Апскейл (опционально) | FSR1/NIS/CAS (сторонние компоненты NativeXRenderer, MIT) | `6af3de0` | MIT |

## 10. Рекомендуемая стратегия интеграции

> **Статус выполнения фаз — в [INTEGRATION.md](INTEGRATION.md).** Фаза 0
> завершена; фаза 1 реализована кодом (каркас хоста, платформенный слой,
> сборочные скрипты) и ожидает NDK-валидации.

**Фаза 0 — Аудит (этот документ).** Завершается после рецензии.

**Фаза 1 — Каркас Android-хоста (без игры).**
Скомпилировать переносимое ядро ReXGlue (предпочтительно форму дерева BSD-3
`sdk/` из nfsmw-nx v0.10.0, свёрстанную с форком nx-mod + патчами
mini-ninjas) под Android arm64. Реализовать платформенный слой ReXGlue на
кусках nxnative-android: front end в духе `front_android.c` (NativeActivity +
жизненный цикл Vulkan-поверхности), потоки из `plat_android.c`, сток AAudio за
интерфейсом аудио-драйвера SDK, MediaCodec для кадров видео, гаптика,
упаковка через `build_apk.py`. Критерий выхода: тесты хоста SDK + демо
native-activity проходят на устройстве.

**Фаза 2 — Рекомпилированная игра загружается (ввод в строй эмуляции Xenos).**
Регенерировать трансляцию Mini Ninjas из проверенного `default.xex`
пользователя (`minininjas.toml` + `generate.sh` + корутинный патч +
perf-проходы без изменений). Связать сохранённый игровой слой
(`minininjas_app.h`, корутины, нативные хелперы, библиотека шейдеров) с
Android-хостом. Первые кадры — через *простейший* корректный Vulkan-путь:
либо собственный командный процессор Xenos от ReXGlue (BSD-3, из
`sdk/src/graphics/vulkan`), либо null/passthrough GPU для CPU-валидации.
Следовать порядку nfsmw-nx `porting-another-game.md`: сначала логика, потом
скорость рендера. Критерий выхода: меню/уровни работают с корректным
поведением игры (аудио/циклические/корутинные фиксы mini-ninjas здесь
регрессионно тестируются).

**Фаза 3 — Нативный Vulkan-рендерер с сохранённым игровым декодом.**
Оставить читатель PM4 и идентификацию шейдеров mini-ninjas-nx (его
игроспецифичный декод), заменить бэкенд deko3d на Vulkan-рекордер,
структурированный как nfsmw-nx `nfsmw_nativo_*` (3-слотовые кадры,
resolve-swap, кэш текстур с untiling, кэш пайплайнов). Использовать
методологию observer/trace из NativeXRenderer для верификации восстановления
состояния и фиксы `spv_android.py` для Android-драйверов. Транслировать
шейдеры офлайн (конвейер XenosRecomp) в библиотеку формата `.dslib`,
собираемую локально из данных игры пользователя.

**Фаза 4 — Оптимизации с замерами по nfsmw-nx `measuring.md`.**
Применять в порядке, в котором доноры нашли их выгодными: уровень сборки
(LTO/PGO/прямые вызовы — mini-ninjas `optimize_codegen`/`local_regs` и nfsmw
`share_registers`), усмирение busy-wait, удаление аллокаций из ring-потока,
выборочный read-back, перенос GPU-гард mini-ninjas v1.0.6–1.0.8 (clear-ы,
размеры MSAA, патч травы) с семантики deko3d на Vulkan.

**Ограждения.**
- Никаких данных игры, XEX, сгенерированного кода или байтов шейдеров в Git;
  хэш из аудита (`2747afb1…`) закрывает codegen.
- Заголовки происхождения в каждом файле + обновления таблицы §9 для каждого
  импортированного файла.
- GPL-3.0 для combined-работы; папка `LICENSES/` по практике mini-ninjas-nx;
  перелинковка LGPL задокументирована.
- Switch-эксклюзивный код (deko3d, Horizon, проигрывание NVN, патчи Mesa NVK)
  никогда не копируется вслепую; каждое исключение фиксируется в §7.

---

*Аудит выполнен по живым клонам 2026-12-06. Коммиты выше — авторитетная
запись того, что изучалось; повторить аудит, если донор сдвинется до импорта
его кода.*

---

*Английская версия этого документа: [DONOR_AUDIT.en.md](DONOR_AUDIT.en.md).*
