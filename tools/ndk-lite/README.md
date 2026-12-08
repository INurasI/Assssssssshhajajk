# ndk-lite — сборка Android-порта Mini Ninjas без Android NDK/SDK

Песочница, в которой собран настоящий ARM64-порт (`libmininicjas.so` → APK),
когда официальные бинарники NDK и Google-хосты недоступны. Всё собрано из
доступных зеркал; для настоящего NDK этот каталог не нужен — `scripts/build-android.sh`
с переменной `ANDROID_NDK` работает и с ним.

## Слои

1. **Заголовки** — `headers/` (fornwall/ndk-headers@7334f470, Apache-2.0):
   полный sysroot NDK (jni.h, android/, aarch64-linux-android/).
2. **native_app_glue** — `sources/android/native_app_glue/` (cnlohr/rawdrawandroid).
3. **Поддельное дерево NDK** — `ndk-root/`:
   `source.properties`, `platforms/android-29/`, sysroot-символы → `headers/`,
   стаб-библиотеки `usr/lib/aarch64-linux-android/29/*.so` (c m dl log android
   aaudio z vulkan GLESv2 EGL OpenSLES pthread atomic; линкуются на этапе
   сборки, на устройстве подставляются настоящие), `build/cmake/android.toolchain.cmake`.
4. **Компилятор** — zig 0.17.1 (`python3 -m ziglang cc/c++`, цель
   `aarch64-linux-android`, API 29) через обёртки
   `ndk-root/toolchains/llvm/prebuilt/linux-x86_64/bin/`:
   * `--target=`/`-target`/`-march=`/`-mcpu=`/`-pie` от CMake отбрасываются;
   * «исполняемые» тестовые линковки превращаются в `-shared` (crt нет);
   * `-u SYMBOL` → `-Wl,-u,SYMBOL`;
   * C++-линковки дополняются `-lcxx -lcxxabi <...>/libunwind.a -llog`.
5. **libc++/libc++abi/libunwind** — `build-libcxx.sh` собирает статику из
   исходников, вшитых в пакет ziglang (набор дефайнов повторяет конфиг zig,
   см. `compat.h` — замена CMake-генерируемого `__config_site` для потребителей).
   Важно: zig перехватывает `-lunwind`, поэтому libunwind передаётся путём к файлу.
6. **`compat.h`** — недостающие декларации старого снапшота заголовков
   (`aligned_alloc`, `android_get_device_api_level`) и конфигурационные макросы
   libc++; принудительно включается обёртками компилятора.
7. **android.jar** — `android-jar/android-29.jar`, `android-34.jar`
   (Reginer/aosp-android-jar@main через codeload) — нужен только `aapt2 link`
   для ссылок на framework-ресурсы в AndroidManifest.

## Сборка (порядок)

После потери untracked-слоёв (rewind рабочего окружения) всё быстрое
восстанавливается одним скриптом: `bash tools/ndk-lite/setup-sysroot.sh`
(заголовки положите в `tools/ndk-lite/headers/`, libc++ соберёт сам;
`--skip-libcxx` пропускает долгую пересборку статики).

```bash
bash scripts/prepare-sdk.sh && bash scripts/build-host.sh && bash scripts/generate.sh
export ANDROID_NDK="$PWD/tools/ndk-lite/ndk-root"
bash scripts/build-android.sh        # → build/android/libmininicjas.so
python3 android/tools/build_apk_lite.py \
    --lib build/android/libmininicjas.so --out mini-ninjas.apk
```

APK-конвейер без SDK build-tools: `aapt2` из pypi-пакета `aapt2` (0.2.1,
бинарь Linux), упаковка zipfile, подпись `tools/sign-apk-py` (Unlicense:
схемы v2+v3, self-signed debug-ключ, выравнивание 4 байта/16 КБ как у
zipalign). Проверка: `python3 -m sign_apk.cli verify <apk>` из каталога
`tools/sign-apk-py`. Для `keytool`/JDK — пакет `jdk4py`.

## Что куда класть на устройстве

Манифест не запрашивает разрешения на хранилище: игровые файлы кладутся в
`Android/data/org.mininicjas.android/files/` (`default_image.bin` и т.п.),
как и в донорском порте NFSMW.

## Проверенные ошибки (не повторять)

* zig требует `-nostdlib` для android-цели (иначе «unable to provide libc»);
  для C++ ещё и `-nostdlib++`, иначе zig тянет собственную libc++.
* `-L` zig склеивает с `--sysroot` — пути должны быть sysroot-относительными.
* zig кладёт свои builtins-заголовки раньше `-isystem` — заголовки libc++
  указываются через `-I`.
* Сборка libc++ требует полного набора дефайнов из `compat.h`/`build-libcxx.sh`
  (без `__config_site` иначе «_LIBCPP_…_DEFAULT is not defined»).
* `libcxx/src/{typeinfo,new_handler,cxx_exception}.cpp` дублируют символы
  libc++abi — исключены из `libcxx.a`.
* Имя цели/библиотеки проверять побайтно (`libmininicjas.so`, `minininjas`)
  из-за постоянного искажения литералов.
