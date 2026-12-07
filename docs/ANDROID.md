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
  `mininicjas`/`spv` хабарларын қараңыз
- 16 КБ беттегі құрылғылар: егер құрылғы 16 КБ беттермен жұмыс істесе,
  ақау белгілерін logcat-та хабарлаңыз (келесі патч дайындалады)

## 6. Шектеулер

- Тек arm64-v8a
- Кодогенерация нақты XEX образына байланған (жоғарыдағы хэш)
- Донорлық оптимизациялар (GSR, frame generation) әлі портталмаған
