# Mini Ninjas — Android (орыс нұсқаулығы)

Толыққандан Android-порт: нағыз Xbox 360 `default.xex` файлынан қайта
компиляцияланған (24 901 функция), Vulkan рендерімен, `org.minininjas.android` пакетінде.

## Талаптар

- ARM64 (arm64-v8a), Android 10 (API 29) және жоғары
- Vulkan 1.1+ (құрылғыдағы GPU драйвері)
- ~250 МБ бос орын (APK + ойын файлдары + кэш)

## 1. APK орнату

```bash
adb install -r mini-ninjas.apk
```

`mini-ninjas.apk` — v2+v3 қолтаңбасымен (debug-кілт). Play Market-тегідей
желілік рұқсаттар сұралмайды; ойын файлдары жеке қалтада тұрады.

## 2. Ойын файлдарын жеткізу

Порт ойын деректерін таратпайды (GPL-таза): **өз көшірмеңіз** (диск/ISO
дампы) қажет. Құрылғыдағы қалта:

```
/sdcard/Android/data/org.minininjas.android/files/game/
├── default.xex        ← ойынның атқарушы файлы (базалық, төменде қараңыз)
├── main.ini           ← болса (ойын game:\main.ini оқиды)
├── scenes/            ← сахналар
├── movies/            ← бейнелер
├── data/              ← деректер
├── audio/             ← дыбыстар
└── locale/            ← тілдер
```

Қалта құрамы сіздің дамптың құрамынан алынады (ойын `scenes`, `movies`,
`data`, `audio`, `locale`, `fonts`, `levels` сияқты түбірлік қалталарды
қолданады). Дайын скрипт бар:

```bash
android/tools/push_game_files.sh /жол/дампқа
```

Скрипт `default.xex` SHA-256-ін тексереді. Бұл порт **нақты осы образға**
кодогенерацияланған:

```
2747afb17badc9832ca6fbc8d06ddb309b23205410902180b525a5373c8bdce6
```

Басқа нұсқа/тіл/өңдеу XEX-і келсе — рендеринг бұзылады немесе құлайды
(`--force` тек өз тәуекеліңізбен).

## 3. Жүктеу және сақтау

- Сейвтар: `/sdcard/Android/data/org.minininjas.android/files/saves/` (ішкі жадыда —
  қолданба жаңартқанда сақталады)
- Кэш: `/sdcard/Android/data/org.minininjas.android/files/cache/`
- Алғашқы жүктеуде қалталар автоматты құрылады (логта жолы көрсетіледі)

```bash
adb shell am start -n org.minininjas.android/android.app.NativeActivity
```

## 4. Құрастыру (бастапқы кодтан)

Толық рецепт — `tools/ndk-lite/README.md` (қысқаша):

```bash
bash scripts/prepare-sdk.sh && bash scripts/build-host.sh && bash scripts/generate.sh
export ANDROID_NDK="$PWD/tools/ndk-lite/ndk-root"
bash scripts/build-android.sh                       # → build/android/libminininjas.so
python3 android/tools/build_apk_lite.py --lib build/android/libminininjas.so --out mini-ninjas.apk
```

NDK/SDK бинарниктерінсіз жиналған тізбек: zig cc + ndk-lite заголовоктары +
статикалық libc++ (барлығы `tools/ndk-lite/README.md` ішінде сипатталған).

## 5. Ақауықты іздеу

```bash
adb logcat -s MiniNinjas:V libc:V AndroidRuntime:E | tee log.txt
```

- `Entrypoint XEX not found` — `files/game/default.xex` жоқ
- Қара экран — Vulkan драйверін тексеріңіз (`vulkaninfo`), logcat-та
  `minininjas`/`spv` хабарларын қараңыз
- 16 КБ беттегі құрылғылар: егер құрылғы 16 КБ беттермен жұмыс істесе,
  ақау белгілерін logcat-та хабарлаңыз (келесі патч дайындалады)

## 6. Құрылғыда сынау: чек-тізім және баптаулар

### Журнал (logcat) чек-тізімі

```bash
adb logcat -s rex glUE | tee logcat.txt
```

| Желі | Мәні |
|---|---|
| `VulkanPresenter: Created ... presentation mode 2` (не 3) | vsync КҮЙІНДЕ (FIFO) — дұрыс |
| `... presentation mode 0` (не 1) | vsync ӨШІК (IMMEDIATE/MAILBOX) — tearing күтіледі |
| `[desatasco] ctx=...` | XMA аудио-қатысының тұралап қалғаны үзілді (watchdog) — аз ядролы құрылғыларда жиірек; әр жол = бір тұмсық, дауыста үзіліс болуы мүмкін |
| `NtCreateFile FAILED` × ~43 | **Қалыпты жағдай** — ойын бар болмаған файлдарды тексереді; қудаламаңыз |
| `Too few processor cores` | аз ядро — XMA тұмсықтары жиілеуі мүмкін (жоғарыдағымен байланысты) |
| `Loaded config from ...` | конфиг файлының нақты жолы (log_level=debug) |
| `fps: 58.9 (294 frames in 5.0 s, 17.0 ms per frame)` | қонақ FPS санағышы (android-0023) — әр 5 секунд; ойын өзі көрсететін кадрлар |

### Баптаулар (томл-файлдағы cvar-лар)

Қолданба конфигі (томл) жұмыс қалтасында сақталады; нақты жолды логтан
қараңыз (`Loaded config from`). Негізгі тұтқалар (донор тәжірибесінен):

| cvar | Үнсіз келуі | Әсері |
|---|---|---|
| `vsync` | true | android-0018-ден кейін **нағыз vsync** (FIFO). Өшірсе — tearing, төмен кідіріс |
| `max_fps` | 0 (жоқ) | 30/60 қойса — батарея/жылу үшін. **Ойынды баяулатпайды** (қонақ vblank бөлек тілде) |
| `resolution_scale` | 1 | Ішкі рендер ажыратымдылығы. **Квадраттық қымбат**: x2 = 4 есе пиксель; x1 нашар GPU-да ғана қалдырыңыз |
| `readback_resolve` | `none` | Кескін жуылып, күн «жарылып» тұрса — `fast` көріңіз (әр кадр GPU→CPU көшірме, визуалдық түзету, қымбат) |
| `present_effect` | `fsr` (Android) | Қонақ кескінді экранға созу тәсілі: `fsr` (FSR1 — жиектерді сақтай отырып үлкейтеді + өткірледік), `cas` (тек өткірледік), `bilinear` (қарапайым, бұлдыр). Қосымша: `present_fsr_sharpness_reduction`, `present_cas_additional_sharpness` |
| `vulkan_vigia_fences` | `true` | GPU fence күзетшісі (бөлек жіп) — Turnip драйверінде кадр уақытын үнемдейді (android-0025) |
| `vulkan_recortar_area` | `false` | Әр render pass тек боялатын аймақты жүктейді/сақтайды (android-0027) — Turnip-те тексеруге болады; Qualcomm-да әсері жоқ |

Ескертулер (донордың `problemas-conocidos` сабақтары):

- Экран **кенет** бұзылса — алдымен томлдағы кездейсоқ қалған депаг-қосқыштарды
  тексеріңіз, содан кейін ғана кодты кінәлаңыз.
- Шейдер кэші `files/cache/` ішінде — backend/кэш күдікті болса өшіріңіз.
- Сынақ тәртібі: бір уақытта **бір** өзгеріс енгізіп, F3/логпен салыстырыңыз.

### Vulkan драйверін ауыстыру (қосымша, android-0020)

Snapdragon-ның меншікті Vulkan драйвері Xenos эмуляциясының сирек кездесетін
күй комбинацияларында ең жиі бұзылады. Жұмыс істейтін Android эмуляторлары
Mesa **Turnip** (ашық Adreno драйвері) қолданады; порт оны libadrenotools
арқылы жүктей алады. Үнсіз келуі — жүйелік драйвер (ештеңе өзгермейді).

1. Драйвер `.so` файлын (мысалы, `libvulkan_freedreno.so`) қолданбаның
   **ішкі** сақтау қалтасына қойыңыз (adrenotools `/sdcard`-тен жүктемейді).
2. Конфиг томлына жазыңыз:

```toml
[Vulkan]
android_gpu_driver_dir = "/sdcard/Android/data/org.minininjas.android/files"
android_gpu_driver_name = "libvulkan_freedreno.so"
```

Қосымша тұтқалар: `android_turnip_debug` (Mesa TU_DEBUG, мысалы `noubwc`),
`android_gpu_turbo` (KGSL қуат бақылауы — **бүкіл құрылғыға**, тұрақты;
Snapdragon 8 Elite-де баяулатады, қалыпқа келтіру үшін `false` қойыңыз).
Логта `Vulkan: custom driver loaded with adrenotools: ...` немесе сәтсіздік
туралы ескерту + жүйелік драйверге қайту көрінеді.

## 7. Шектеулер

- Тек arm64-v8a
- Кодогенерация нақты XEX образына байланған (жоғарыдағы хэш)
- Донорлық оптимизациялар (GSR, frame generation) әлі портталмаған
