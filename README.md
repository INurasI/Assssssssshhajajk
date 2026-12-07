# Mini Ninjas — Android (Vulkan)

Нативный Android-порт Xbox 360-версии **Mini Ninjas**: код игры
(PowerPC) статически рекомпилируется в AArch64 средствами
[ReXGlue](https://github.com/rexglue/rexglue-sdk), рендеринг — Vulkan.
Проект не является эмулятором и не включает файлы игры: нужна собственная
поддерживаемая копия `default.xex` (Title ID 534307E4, SHA-256
`2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6`).

**Статус:** платформенный слой и гибридный движок реализованы; CI собирает
и линкует `libminininjas.so` под NDK (см. [docs/INTEGRATION.md](docs/INTEGRATION.md));
фаза замеров на устройстве — см. [docs/DEVICE.md](docs/DEVICE.md).

## Структура

| Каталог | Содержимое | Происхождение |
|---------|------------|---------------|
| `src/`, `shaders/`, `tools/`, `patches/`, `minininjas.toml` | Игровая логика, codegen-манифест, CPU-оптимизации | [mini-ninjas-nx](https://github.com/infriker/mini-ninjas-nx) @ `7c83f001`, GPL-3.0 |
| `android/` | NativeActivity, окно/цикл UI, AAudio, ввод, гаптика, APK | адаптация [nxnative-android](https://github.com/RogelioLB/nxnative-android) @ `d23d7a3` (MIT) и слоёв nx-mod/rexglue-sdk-nx @ `678f3ff2` (BSD-3) |
| `scripts/` | `prepare-sdk.sh` (пин SDK + 25 патчей), `generate.sh`, `build-android.sh` | адаптация mini-ninjas-nx (GPL-3.0) |
| `docs/` | Аудит доноров, журнал интеграции, сборка | — |
| `sdk/` | Пинённый ReXGlue SDK (создаётся `prepare-sdk.sh`, не в git) | nx-mod/rexglue-sdk-nx, BSD-3-Clause |

## Быстрый старт

```sh
scripts/prepare-sdk.sh                 # SDK @ 678f3ff2 + 25 патчей
# положите assets/game/default.xex (ваша копия; проверяется SHA-256)
scripts/build-host.sh && scripts/generate.sh   # трансляция PPC→C++
scripts/build-android.sh               # NDK r27+, ANDROID_HOME
python3 android/tools/build_apk.py --lib build/android/libminininjas.so --out mini-ninjas.apk
adb install -r mini-ninjas.apk
# игровые файлы: Android/data/org.minininjas.android/files/game/
```

## Документация

- [docs/DONOR_AUDIT.md](docs/DONOR_AUDIT.md) — аудит доноров: коммиты,
  переиспользуемые компоненты, лицензии, стратегия интеграции
  ([английская версия](docs/DONOR_AUDIT.en.md))
- [docs/INTEGRATION.md](docs/INTEGRATION.md) — журнал фаз и проверок
- [docs/DEVICE.md](docs/DEVICE.md) — руководство по устройству: сборка APK,
  установка `default.xex`, каталоги, диагностика, замеры
- [android/README.md](android/README.md) — платформенный слой и provenance
- [docs/building.md](docs/building.md) / [docs/porting.md](docs/porting.md) —
  исходные доки mini-ninjas-nx (Switch-сборка, портинг-заметки)

## Лицензии

Комбинированная работа — **GPL-3.0-or-later** ([LICENSE](LICENSE));
сторонние компоненты сохраняют собственные лицензии — см. [NOTICE](NOTICE) и
[LICENSES/](LICENSES/). Код игры и ассеты не входят в репозиторий и не
покрываются этими лицензиями. Mini Ninjas, Xbox, Nintendo Switch и Android —
товарные знаки соответствующих владельцев; проект не аффилирован с ними.
