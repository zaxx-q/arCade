# Android

arCade berjalan di Android sebagai satu file **.apk**, dibangun tanpa Gradle, tanpa Android Studio, dan tanpa kode Java/Kotlin. Dokumen ini menjelaskan apa yang ada, cara membangunnya sendiri, cara menyiapkan kunci penandatanganan rilis, dan apa yang sudah serta belum terbukti.

## Ringkasan

| | |
|---|---|
| Hasil | `arCade-vX.Y.Z-android-arm64.apk` di halaman Releases (satu file, seperti build Linux dan Windows) |
| Perangkat | Android 8.0 (API 26) ke atas, CPU **arm64-v8a** (hampir semua HP modern; emulator x86 belum didukung) |
| Orientasi | landscape (kedua arah), layar penuh |
| Yang bisa dimainkan | hub + keempat game di menu (`beat_dodge`, `different_color`, `gritty_golf`, `loop_lap`) dengan kontrol sentuh. Game di `deferred/` (arsip, terkunci sampai vault terisi) ikut terbangun dan semuanya sudah punya kontrol sentuh, **Synthwave City** juga (fase 3d: gerakan jari versi web, belum diuji di HP) |
| Leaderboard online | **menyala** (fase 5, belum diuji di HP): libcurl + mbedTLS statis, sertifikat Mozilla di dalam aplikasi, izin INTERNET. Lihat [bawah](#leaderboard-online-di-android) |
| Skor | disimpan di folder privat aplikasi (`scores.txt`); terhapus saat aplikasi di-uninstall |
| Identitas aplikasi | package `io.github.zaxx_q.arcade`. **Jangan diubah** setelah ada yang memasangnya: skor, update, dan kunci terikat pada nama ini (satu baris di `android/AndroidManifest.xml`, dan `PACKAGE` di `tools/verify_apk.sh`) |

## Memasang dari Releases

1. Unduh `arCade-vX.Y.Z-android-arm64.apk` di HP, lalu buka. Android akan meminta izin "pasang aplikasi dari sumber ini" untuk browser atau file manager yang dipakai.
2. Play Protect mungkin memperingatkan bahwa aplikasi tidak dikenal (aplikasinya tidak lewat Play Store). Itu wajar untuk APK dari luar toko.
3. Versi baru dipasang **di atas** versi lama (kunci penandatangan sama, `versionCode` naik), skor tetap ada. `SHA256SUMS.txt` di rilis dipakai untuk memeriksa unduhan.

APK dari menu **Actions -> Android -> Run workflow** (atau dari pull request) memakai kunci sekali pakai: itu hanya untuk mencoba. Android menolak memasangnya di atas rilis (dan sebaliknya), jadi uninstall dulu; skor ikut hilang.

## Kontrol sentuh

Layar sentuh dipakai lewat lapisan yang sama untuk semua game (`core/src/touch.c`, murni C dan diuji; `core/gfx/gfx_touch.c` menggambar dan membaca jari):

- Skema bawaan (`TOUCH_SCHEME_STICK`): joystick virtual di kiri bawah (arah, dan menu), tombol aksi bulat di kanan bawah (Enter/Spasi), tombol kecil kembali (Esc) di atas joystick, dan tombol keyboard layar di atas tombol aksi.
- Setiap loop game memulai dengan skema bawaan; sebuah game bisa meminta skema lain lewat `arcade_touch_scheme()` tepat setelah `arcade_loop_begin()`:
  - `TOUCH_SCHEME_LEFT_RIGHT` (game lane: Beat Dodge dan Beat Catch): joystick menjadi tombol panah **kiri** dan tombol aksi menjadi tombol panah **kanan**, sama besar dan di dua sisi layar tempat jempol berada. Satu ketukan = satu langkah (sama dengan tombol panah di keyboard); dua jempol sekaligus tidak menghilangkan ketukan. Ketuk sebuah lane (di mana saja pada layar) untuk langsung loncat ke lane itu, seperti tombol angka; jari yang digeser ke lane lain ikut pindah.
  - `TOUCH_SCHEME_FINGERS` (game yang diterbangkan dengan jari itu sendiri, Synthwave City): tanpa joystick dan tombol aksi; seluruh layar milik jari, **dua** jari menjadi penunjuk (`ArcadeInput.touches`, `aim_x/aim_y` jari pertama, `aim2_x/aim2_y` jari kedua; jari ketiga diabaikan; bila jari pertama diangkat, jari kedua menjadi penunjuk). Tombol kembali di pojok kiri bawah, tombol keyboard di pojok kanan bawah, tombol huruf di atasnya. Dua bidang baru di `ArcadeInput` (`touches`, `aim2_x`, `aim2_y`; nol di komputer dan monyet, jadi game lain tidak terpengaruh).
  - `TOUCH_SCHEME_POINTER` (layar yang isinya hanya ketukan, misalnya daftar lagu): tanpa joystick, tombol aksi, dan tombol keyboard, karena ketiganya menutupi menu dan menelan ketukan yang ditujukan ke menu. Hanya tombol kembali yang tersisa, di pojok kiri bawah.
- **Tombol huruf** (`arcade_touch_keys("RUC")`, dipanggil game tepat setelah `arcade_loop_begin()`; paling banyak 4, yang pertama paling bawah): lingkaran kecil berhuruf di tepi kanan layar, dalam satu kolom tepat di atas tombol keyboard (di layar ketukan, yang pertama menempati tempat tombol keyboard). Satu ketukan = huruf itu "diketik" sekali, persis seperti papan ketik (masuk sebagai `ArcadeInput.typed`), tanpa membuka keyboard layar; game tidak perlu membaca apa pun yang baru. Berlaku di semua skema, dan setiap loop mulai tanpa tombol huruf. Seperti tombol kembali: bekerja saat jari mendarat, jarinya bukan penunjuk sesudahnya, dan jari yang digeser ke atasnya tidak menekannya. Di layar 16:9 kolom ini menutupi sedikit tepi kanan area main; di layar yang lebih lebar (hampir semua HP) kolomnya berada di samping area main.
- **Hub meminjamkan layarnya** (`arcade_touch_controls(true)`, dipakai saat pemain terbang di kota latar): kontrol game tampil di atas menu, dan tombol kembali satu ketukan (tanpa pertanyaan, karena tidak ada yang hilang) menekan Esc, yang mengembalikan menu. `arcade_touch_zone_at(x, y)` memberi tahu hub bila sebuah ketukan jatuh di petunjuk bawah layar (zona ketukan), supaya ketukan itu tidak ikut dianggap ketukan di latar.
- **Miring HP** (`arcade_tilt_use(true)`, dipanggil game yang dikemudikan dengan memiringkan HP, yaitu Post It, tepat setelah `arcade_loop_begin()`; setiap loop mulai tanpa miring): `arcade_tilt(&x, &y)` memberi kemiringan dalam g, x positif bila tepi **kanan** layar yang rendah, y positif bila tepi **atas** yang rendah (0,5 = 30 derajat). "Rata" bukan "tergeletak di meja", tetapi cara HP dipegang saat game mulai atau dilanjutkan (`arcade_tilt_recentre()`): 0,5 detik pertama kemiringan nol sementara tangan menetap, lalu semuanya diukur dari pose itu; HP yang terbalik atau berdiri ditangani, memutar layar (rotasi berubah) memasang ulang pose rata. Hitungannya murni C di `core/src/accel.c` (diuji `tests/test_accel.c`: sumbu layar untuk empat rotasi, penghalusan gravitasi, pose rata, tanda untuk semua pose, jepitan, bacaan bukan gravitasi diabaikan, keheningan panjang); `core/gfx/gfx_accel.c` menyambungkannya ke game (dan mengurus HP khayalan di komputer); `core/gfx/gfx_android.c` membaca sensornya.
  - **Pembacaan sensor:** `ASensorManager_getInstanceForPackage` (API 26; nama paket diambil dari `/proc/self/cmdline`), antrean event yang dipasang ke looper activity dengan callback (`ALOOPER_POLL_CALLBACK`): raylib memanggil `ALooper_pollOnce` sekali per bingkai, dan callback itu dijalankan di dalam panggilan tersebut, di thread game, tanpa thread tambahan dan tanpa kunci (raylib tidak pernah melihat event-nya karena hanya sumber ber-ident yang diteruskan). 60 pembacaan per detik (atau paling cepat yang bisa sensor). Sensor **hanya menyala selama game memintanya dan aplikasi di depan**: mati saat `APP_CMD_PAUSE` / `LOST_FOCUS` (raylib berhenti polling dan memblokir saat itu, dan sensor yang tidak dibaca tetap menguras baterai dan membangunkan loop enam puluh kali per detik), menyala lagi saat `GAINED_FOCUS`, dan pose rata dipasang ulang.
  - **Rotasi layar:** `Display.getRotation()` lewat JNI (`getWindowManager().getDefaultDisplay()`, dengan pengecualian JNI dibersihkan; thread di-attach hanya bila belum), dibaca empat kali per detik selama sensor menyala; bila JNI gagal, layar lebar dianggap rotasi 1. Pemetaan (sumbu perangkat ke sumbu layar kanan dan atas): rotasi 0 `(x, y)`, 1 `(-y, x)`, 2 `(-x, -y)`, 3 `(y, -x)`; pembacaan Android menunjuk ke **atas** saat diam, jadi gravitasi adalah kebalikannya.
  - **Di komputer** tidak ada akselerometer: `arcade_tilt_use()` mengembalikan false dan game memakai mouse dan keyboard seperti biasa. `ARCADE_ACCEL_SIM=1` membuat HP khayalan yang dipegang miring 45 derajat dalam mode landscape dan diayun pelan (kiri-kanan tiap 7 detik, atas-bawah tiap 4,6 detik), dengan pembacaan mentah dalam sumbu perangkat, jadi seluruh jalur ke game sama dengan di HP (dipakai `--smoke`, lihat `run_tilt_check` di `app/smoke.c`).
- Jari pertama yang menyentuh sebuah kontrol "memilikinya" sampai diangkat; jari kedua bebas dipakai kontrol lain (bergerak sambil menembak).
- Tombol kembali meminta dua ketukan (ketukan pertama hanya bertanya, supaya tidak keluar karena salah sentuh).
- Hub: ketuk latar kota untuk menerbangkannya (seperti klik di komputer; menu hilang, kontrol jari Synthwave City muncul, dan tombol kembali, satu ketukan, mengembalikan menu), ketuk item menu, ketuk petunjuk di bawah layar (L, N, B...), dan keyboard layar muncul untuk mengisi nama pemain. Di leaderboard, ganti game dengan tombol panah `<` dan `>` di kiri dan kanan judul game (bisa diklik di komputer dan diketuk di HP; tombol ini hanya tampil di tab lokal dan online, tidak saat mencari pemain); petunjuk "Left/Right" di bawah layar tetap bisa diketuk. Daftar game **digeser dengan jari** (arsip yang sudah terbuka punya lebih dari 10 baris): sebuah sentuhan baru menjadi ketukan atau geseran setelah jari bergerak atau diangkat, jadi baris **dibuka saat jari diangkat** di baris yang sama dengan tempat jari mendarat, bukan saat menyentuh. Logikanya murni C di `core/src/listdrag.c` (diuji `tests/test_listdrag.c`); mouse memakai jalur yang sama di komputer.
- **Kembali dari kota ke menu** (`HubFly`, `core/src/hubfly.c`, murni dan diuji `tests/test_hubfly.c`): tombol kembali Android menekan Esc saat jari mendarat, dan sentuhan yang sama itu juga "klik kiri" bagi raylib pada bingkai yang sama; zona ketuk petunjuk bawah layar tidak terdaftar selama menu tersembunyi, jadi sentuhan itu dianggap ketukan di latar dan menyembunyikan menu lagi (menu tampak sepersekian detik lalu hilang terus). Sekarang sentuhan yang mengembalikan menu **terkunci sampai jarinya diangkat**, dan klik yang menyembunyikan menu baru menjadi kontrol terbang (seretan melihat) setelah jarinya bergerak lebih dari jarak ketuk atau diangkat, jadi ketukan pertama tidak memutar kamera.
- Tombol Back Android diteruskan ke game sebagai `KEY_BACK` (sama dengan Esc).
- Di komputer: `ARCADE_TOUCH_UI=1 build/dev/bin/arCade` memakai tampilan sentuh dengan mouse sebagai satu jari, tanpa perlu HP.

## Cara kerjanya

```
cmake --preset android-arm64  ->  libarcade.so      (NDK, C99, raylib platform Android; tests dan tools/ tidak ikut)
tools/build_apk.sh            ->  arCade-....apk     (aapt2 + zip + zipalign -P 16 + apksigner)
tools/verify_apk.sh           ->  pemeriksaan dengan tool asli (dijalankan CI setelah build)
```

| File | Peran |
|------|-------|
| `android/AndroidManifest.xml` | satu `NativeActivity` (`hasCode="false"`, `android.app.lib_name = arcade`), landscape, tanpa permission, `extractNativeLibs="false"` |
| `android/res/`, `android/make_icon.py` | ikon adaptif dan tema layar penuh; PNG dibuat ulang dengan `python3 android/make_icon.py` (butuh Pillow) |
| `cmake/ArcadeRaylib.cmake` | raylib `PLATFORM=Android`; mencari NDK lewat `ANDROID_NDK`, `CMAKE_ANDROID_NDK`, atau path toolchain |
| `app/CMakeLists.txt` | hub menjadi `libarcade.so` (SHARED), `-u ANativeActivity_onCreate`, alignment 16 KB, di-strip saat Release |
| `core/gfx/gfx_android.c` | folder data privat, suara dibisukan saat aplikasi tidak di depan, dan akselerometer (sensor lewat looper, rotasi layar lewat JNI) |
| `core/gfx/gfx_accel.c` | `arcade_tilt_use/arcade_tilt/arcade_tilt_recentre` untuk game; di komputer, HP khayalan (`ARCADE_ACCEL_SIM=1`) |
| `tools/build_apk.sh` | membuat, meluruskan (zipalign), dan menandatangani APK; `--version-code X.Y.Z` mencetak `versionCode` |
| `tools/verify_apk.sh` | memeriksa APK jadi: paket, versi, SDK, ABI, tanpa permission, tanda tangan, alignment 16 KB, library hanya butuh library sistem |
| `.github/workflows/android.yml` | workflow yang dipanggil `release.yml` dan `ci.yml`, atau dijalankan manual |

`versionCode = (major * 1000 + minor) * 1000 + patch`: selalu naik mengikuti versi, itu yang dibandingkan Android untuk memutuskan "update". Karena itu `minor` dan `patch` harus di bawah 1000. `minSdk` 26 dan `targetSdk` 35 ada di `tools/build_apk.sh`.

**Kenapa targetSdk 35, bukan 36:** untuk aplikasi yang menargetkan 36, Android 16 menyalakan predictive back secara bawaan sehingga tombol Back tidak lagi sampai ke game sebagai tombol keyboard. `android:enableOnBackInvokedCallback="false"` menahannya, tetapi Google menyebutnya sementara. Naik ke 36 butuh game yang menangani Back dengan cara baru (perlu kode Java/JNI), jadi ditunda.

## Membangun sendiri

Butuh: **NDK r28 atau lebih baru** (r28 meluruskan segmen ke 16 KB sendiri; flag di CMake menjaga NDK lama tetap benar), Android SDK **build-tools 35.0.0+** (zipalign `-P 16`) dengan platform `android-35`, JDK (untuk `keytool` dan `apksigner`), `zip`, Ninja, dan CMake 3.25+.

```bash
export ANDROID_HOME=$HOME/Android/Sdk                     # SDK: build-tools + platforms
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/28.2.13676358   # NDK yang dipakai CI
cmake --preset android-arm64 -DARCADE_VERSION=0.0.0-dev && cmake --build --preset android-arm64
bash tools/build_apk.sh --lib build/android-arm64/lib/libarcade.so --version 0.0.0-dev --out dist/arCade-test.apk
bash tools/verify_apk.sh --apk dist/arCade-test.apk --version 0.0.0-dev   # butuh readelf (binutils) atau READELF=llvm-readelf NDK
adb install -r dist/arCade-test.apk && adb logcat                         # log di HP (cari "raylib" dan "arCade")
```

Tanpa `--keystore`, `build_apk.sh` membuat kunci sekali pakai. Variabel `BUILD_TOOLS_VERSION`, `AAPT2`, `ZIPALIGN`, `APKSIGNER`, dan `ANDROID_JAR` mengganti pencarian tool (lihat `bash tools/build_apk.sh --help`). Tes skrip (tanpa SDK, dengan tool tiruan): `bash tools/tests/test_build_apk.sh && bash tools/tests/test_verify_apk.sh`.

## Kunci penandatangan rilis (sekali saja)

Android hanya mau memperbarui aplikasi jika APK baru ditandatangani **kunci yang sama**. Kunci rilis dibuat sekali, disimpan sebagai secret repository, dan dipakai `release.yml`. Build rilis **gagal dengan sengaja** bila secret-nya belum ada: APK dengan kunci sekali pakai tidak boleh sampai ke rilis (tidak akan bisa diperbarui). Rilis Linux dan Windows tetap terbit tanpa APK (lihat [CI dan rilis](#ci-dan-rilis)).

```bash
keytool -genkeypair -v -keystore arcade-release.jks -alias arcade -keyalg RSA -keysize 2048 -validity 10000
base64 -w0 arcade-release.jks > arcade-release.jks.b64        # macOS: base64 -i arcade-release.jks
gh secret set ARCADE_KEYSTORE_B64 < arcade-release.jks.b64
gh secret set ARCADE_KEYSTORE_PASSWORD                         # password keystore (diminta di terminal)
gh secret set ARCADE_KEY_ALIAS --body arcade                   # opsional: bawaannya "arcade"
# ARCADE_KEY_PASSWORD opsional: kosong berarti sama dengan password keystore (jenis PKCS12 memang menyamakannya)
keytool -list -v -keystore arcade-release.jks | grep "SHA256:"
gh variable set ARCADE_KEY_SHA256 --body "<sidik jari SHA256 di atas>"
```

- `ARCADE_KEY_SHA256` (variable, bukan secret) membuat build rilis gagal bila terpakai kunci yang berbeda dari yang diharapkan, daripada menerbitkan APK yang tidak bisa memperbarui rilis sebelumnya. Sidik jari sertifikat dicetak di ringkasan setiap build rilis.
- **Simpan cadangan `arcade-release.jks` dan passwordnya di tempat aman di luar repository** (pengelola password, bukan git: `*.jks` jangan pernah di-commit). Jika hilang, pengguna harus uninstall dulu sebelum bisa memasang versi baru, dan skor mereka hilang.
- Hanya empat secret itu yang terlihat oleh job Android (`release.yml` menamainya satu per satu; tidak ada `secrets: inherit`), dan hanya pada rilis. Pull request dan run manual tidak menyentuhnya.

## CI dan rilis

- `release.yml` -> job `build-android` -> `android.yml` (`release: true`) -> artifact `release-android` -> ikut dipublikasikan dan masuk `SHA256SUMS.txt`.
- **Belum wajib.** Sampai satu rilis berhasil membawa APK, kegagalan job Android (kunci belum ada, masalah NDK) tidak menahan rilis Linux dan Windows: `publish` jalan tanpa APK dan memberi peringatan di ringkasan. Setelah terbukti hijau, hapus baris `if:` di job `publish` pada `release.yml` supaya Android wajib (lihat [RELEASING.md](RELEASING.md)).
- `ci.yml` menjalankan job `android` pada pull request yang menyentuh kode C, CMake, atau paket Android. Job ini juga belum termasuk `CI OK`; tambahkan ke `needs` `ci-ok` setelah hijau.
- `android.yml` mem-pin NDK `28.2.13676358` (r28c), build-tools `35.0.0`, dan platform `android-35`. Kalau image runner tidak membawanya, `sdkmanager` memasangnya.

## Status verifikasi

**Sudah terbukti** (dijalankan oleh pemilik proyek): CI Android hijau dengan NDK, aapt2, apksigner, dan zipalign asli (run pertama menemukan tiga perbedaan format keluaran tool yang sudah diperbaiki dan diuji), aplikasi terbuka di HP, game berjalan, dan suara jalan.

**Belum dikonfirmasi:**

1. Kontrol sentuh Beat Dodge dan Beat Catch yang baru (dua tombol panah dan ketuk lane): sudah diuji dengan tes unit dan jari skrip di smoke test, tetapi belum dicoba di HP.
2. Perilaku di latar belakang (suara berhenti, lanjut saat kembali), dan pita hitam di sekitar notch pada HP tertentu.
3. HP dengan halaman memori 16 KB (library sudah diperiksa `tools/verify_apk.sh`, tetapi tidak dijalankan di perangkat seperti itu).
4. **Akselerometer di Post It** (kode sensor dan JNI tidak bisa dikompilasi di lingkungan pengembangan tanpa NDK; hanya diperiksa dengan header pengganti, dan CI `android` yang akan mengompilasinya): arah miring (tepi kanan rendah = dunia hanyut ke kanan), rotasi landscape 1 dan 3 (HP dibalik 180 derajat), apakah 0,5 detik "menetap" dan kepekaan 30 derajat nyaman, apakah sensor berhenti saat aplikasi ke latar belakang, dan apakah ketukan jempol yang tidak sengaja memang tidak lagi menjeda.
5. **Release dengan `dry_run = true`** sekali untuk memeriksa kunci rilis, lalu menjadikan job Android wajib (lihat [CI dan rilis](#ci-dan-rilis)).
6. Bila ada yang gagal: `adb logcat`; `UnsatisfiedLinkError` berarti library atau simbol hilang, "dlopen failed ... page size" berarti alignment 16 KB.

## Rencana fase berikutnya

Tiap fase adalah satu PR yang bisa dirilis sendiri. Urutan yang disarankan:

| Fase | Isi | Ukuran | Uji di HP |
|------|-----|--------|-----------|
| 2 | Beat Dodge dan Beat Catch: dua tombol panah dan ketuk lane (sudah dibuat) | selesai | ya |
| 3a | `TOUCH_SCHEME_POINTER` untuk game yang isinya ketukan; game berstik dipakai apa adanya, hanya diperiksa (selesai) | selesai | cepat |
| 4 | OpenGL ES 3.0: renderer GPU Synthwave City (juga untuk latar hub) | selesai, belum diuji di HP | ya |
| 5 | Leaderboard online (libcurl + mbedTLS) | selesai, belum diuji di HP | ya |
| 3b | Tombol huruf di layar ("soft key") untuk R, P, U, C: ghost_loop, laser_mirrors, loop_lap | selesai, belum diuji di HP | ya |
| 3c | Sandbox: bilah tombol besar dan kisi pemilih elemen untuk jari | selesai, belum diuji di HP | ya |
| 3d | Synthwave City dengan sentuhan: gerakan jari versi web (seret = lihat, tahan = terbang, jari kedua = dorong, cubit = zoom, ketuk ganda = ambil alih), mulai di "low", pindah ke renderer CPU bila terlalu lambat saat mulai, dan bisa diterbangkan dari hub | selesai, belum diuji di HP | ya |
| 3e | Hub: menu tidak lagi berkedip saat kembali dari kota; pindah ke renderer CPU lebih cepat bila GPU merangkak; sayap hitam di cakrawala renderer CPU; terbang dengan dua jari tetap bisa melihat; Post It dikemudikan dengan memiringkan HP | selesai, belum diuji di HP | ya |
| 3f | Gritty Golf mencatat skor bagaimanapun pemain kembali ke hub (tanpa tombol "finish"); leaderboard punya tombol panah `<` `>` di kiri dan kanan judul game | selesai, belum diuji di HP | ya |

Fase 4 dan 5 didahulukan dari 3b-3d karena memberi pengaruh paling besar ke tampilan dan fitur, dan karena kontrolnya bisa disempurnakan setelah ada umpan balik dari HP.

### Game satu per satu

Hasil membaca kode dan melihat tangkapan layar dengan `ARCADE_TOUCH_UI=1`; **belum diuji di HP**. Hampir semua game hanya memakai `ArcadeInput`; tombol yang tidak punya padanan sentuh hanyalah huruf lewat `typed`.

| Game | Cara main | Skema | Pekerjaan |
|------|-----------|-------|-----------|
| beat_dodge | lane | `LEFT_RIGHT` + `POINTER` untuk pilih lagu | selesai |
| different_color | ketuk kotak | `POINTER` | selesai |
| gritty_golf | ketuk di mana saja; tombol L/R/P ada di panel kanan; skor masuk leaderboard bagaimanapun pemain kembali ke hub (tidak ada tombol "finish" lagi) | `POINTER` | selesai (lingkaran kontrol tidak lagi menutupi tombol panel "restart") |
| loop_lap | tahan jari di sisi kiri/kanan = BRAKE/GO; P = jeda | `POINTER` + soft key P | selesai |
| absorb_grow, echo_maze, time_shooter | stik (+ aksi, + jari kedua untuk bidik/tembak di time_shooter) | `STICK` (bawaan) | diperiksa lewat tangkapan layar: tidak perlu diubah |
| ghost_loop | stik + aksi; R, U, C untuk ulang/batal/hapus | `STICK` + soft key R U C | selesai |
| laser_mirrors | ketuk cermin; R = reset | `POINTER` + soft key R | selesai (petak di kiri bawah tidak lagi tertutup stik) |
| bw_reflex, new_star, spike_dart, tower_stacker, sort_it | ketuk | `POINTER` | selesai |
| master_juggler | geser jari = gerakkan trampolin | `STICK` (bawaan) | diperiksa: tetap bawaan, karena pilihan level awal memakai Up/Down yang hanya ada di stik; jari lain tetap menggerakkan trampolin lewat penunjuk |
| post_it | miring dengan mouse; klik = jeda | `POINTER` + soft key P, dan dunia dimiringkan dengan **memiringkan HP** (akselerometer); tanpa sensor, bawaan (stik = miring, ketuk = jeda) | selesai (belum diuji di HP: arah, rotasi, kepekaan) |
| sandbox | satu jari melukis; bilah tombol besar: ELEMENT (membuka kisi pemilih), ERASER, kuas - dan +, THERMAL, PAUSE, CLEAR dan RESET (dua ketukan) | `POINTER` + bilah buatan game sendiri | selesai (palet desktop 23 satuan tidak bisa dipakai jari; tidak memakai soft key karena CLEAR dan RESET harus jauh dari tempat jari mulai melukis) |
| synthwave_city | seret = lihat, tahan = terbang, jari kedua = dorong; tur: seret = geser, cubit = zoom, ketuk ganda = ambil alih; tombol G V T B | `FINGERS` + soft key | selesai (fase 3d; juga dari hub: ketuk latar kota) |

**Soft key** (fase 3b, selesai): `arcade_touch_keys("RPU")` menggambar tombol bulat kecil berhuruf yang mengirim `typed`, sehingga game tidak perlu tahu soal papan ketik layar. Satu fungsi baru di `gfx.h`; `ArcadeInput` dan fungsi loop yang ada tidak berubah. Logikanya murni C di `core/src/touch.c` (diuji `tests/test_touch.c`); jari skripnya diperiksa di `--smoke all` (build headless). Yang belum diketahui sampai dicoba di HP: apakah kolom di tepi kanan terjangkau jempol dengan nyaman, dan apakah ukurannya (jari-jari 28, area sentuh 1,3 kali lebih besar) cukup untuk ketukan yang tepat.

Catatan alat: pemeriksaan "jari skrip" di `arCade --smoke all` hanya berjalan di build headless (preset `headless`, yang dipakai CI); di build berjendela 25 pemeriksaannya gagal karena jari buatan hanya dibaca di build headless.

## Synthwave City (renderer GPU) di Android

**Sudah dikerjakan (fase 4), belum diuji di HP.** Sebelumnya Android memakai renderer CPU karena `swc_gpu_available()` hanya menerima OpenGL 3.3/4.3 desktop dan raylib di Android adalah OpenGL ES 2.0; hub (yang memakai kota sebagai latar) dan game ini jadi lebih kasar dan lebih berat (di satu core server 2,3 GHz: sekitar 54 ms per bingkai; di HP belum diukur). Sekarang Android memakai **OpenGL ES 3.0**:

- `cmake/ArcadeRaylib.cmake`: untuk Android raylib dibangun dengan `OPENGL_VERSION "ES 3.0"` dan `libGLESv3` ditautkan (stub `libGLESv2.so` NDK hanya mendeklarasikan fungsi ES 2.0: VAO, instancing, renderbuffer MSAA, blit ada di `libGLESv3.so`).
- `cmake/ArcadeRaylibAndroidPatch.cmake`: raylib 6.2 membuat konteks EGL dengan `EGL_CONTEXT_CLIENT_VERSION` 2 yang ditulis tetap walau dibangun untuk ES 3.0 (spesifikasi EGL mengizinkan konteks 3.x untuk permintaan 2, tidak menjaminnya). Skrip itu mengganti satu baris itu menjadi "3 bila raylib dibangun untuk ES 3.0", dijalankan sekali tepat setelah raylib diambil (aman dijalankan ulang, dan berhenti dengan galat bila baris upstream berubah, bukan membangun diam-diam dengan konteks yang salah). Ini cara yang sama dengan `PATCH_COMMAND` tetapi tetap bekerja bila `FETCHCONTENT_SOURCE_DIR_RAYLIB` dipakai.
- Manifest `glEsVersion` `0x00030000`; `tools/verify_apk.sh` memeriksa `uses-gl-es: '0x30000'` (ada uji negatif untuk APK yang hanya ES 2).
- `deferred/synthwave_city/swc_glsl.[ch]` (murni, diuji `tests/test_swc_glsl.c`): shader tetap ditulis sekali sebagai GLSL 3.30; di konteks ES 3.0 baris `#version 330 core` diganti `#version 300 es` ditambah `precision highp float; precision highp int; precision highp sampler2D;` saat program dibangun (`swc_prog_build`). `swc_gpu_available()` kini juga menerima `RL_OPENGL_ES_30`.
- Tingkat kualitas bawaan di layar sentuh adalah **"low"** (`swc_default_tier()`: tanpa MSAA, tanpa cermin pantulan, tanpa kerumunan, lalu lintas lebih tipis, skala render 0,5 sampai 0,85), untuk game maupun latar hub; di komputer tetap "high". Skala adaptif hanya menukar resolusi, bukan MSAA atau kepadatan, jadi HP mulai dari yang paling ringan (sebelumnya "medium"); tombol V (tombol huruf V di layar) menaikkan tingkatnya: low, high, medium, low.
- **Pindah ke renderer CPU bila GPU terlalu lambat, sekali, saat mulai** (hanya di layar sentuh): `SwcStartupWatch` (`swc_quality.[ch]`, murni dan diuji) mengamati bingkai yang digambar. Pemeriksaan mulai 2,5 detik sesudah mulai (shader dikompilasi, atlas dibangun) dan berjalan paling lama 60 detik. Dua jalan menuju keputusan "GPU TOO SLOW" (pindah ke renderer CPU): **merangkak**, bila waktu bingkai yang dihaluskan di atas 100 ms (di bawah 10 fps) selama 1,5 detik berturut-turut, **tidak peduli** skala render sudah di batas bawah atau belum (menurunkan resolusi tidak akan menolong GPU yang sebegini lambat, dan pemain tidak bisa mengetik namanya selama menunggu); atau **lambat**, bila di atas 40 ms selama 2 detik berturut-turut **dan** skala render sudah di batas bawah tingkatnya. Waktu bingkai dihitung dalam waktu nyata: satu bingkai macet sampai 2 detik tetap dihitung (dulu bingkai 0,5 detik atau lebih diabaikan, sehingga GPU yang merangkak tidak pernah memajukan pemeriksaan), dan yang lebih lama dari itu dianggap aplikasi di latar belakang dan diabaikan. Selama pemeriksaan berjalan, skala render adaptif juga dalam mode "mendesak" (`swc_gpu_set_urgent`): masa tenang 2 detik, turun bila lewat target 0,4 detik, jeda antar langkah 0,4 detik (biasanya 3, 1, dan 1,2 detik), dan satu bingkai yang lambat dihitung sampai 0,25 detik (biasanya 0,1), supaya resolusi turun secepatnya sebelum keputusan diambil. Pemeriksaan berakhir seketika bila pemain menekan G atau V; sesudah pemain memilih GPU dengan G, tidak ada lagi perpindahan otomatis, dan tidak pernah ada perpindahan otomatis kembali. Keputusan diingat selama program berjalan, jadi latar hub dan game dari arsip tidak mengulangnya. Angkanya (`SWC_WATCH_*`, `SWC_ADAPTIVE_URGENT_*`) adalah tebakan yang belum diukur di HP.

Cara memeriksanya tanpa HP: `bash tools/check_es3.sh` membangun arCade terhadap raylib "ES 3.0" di desktop (EGL lewat Mesa, di bawah Xvfb bila tidak ada layar) dan menjalankan `--smoke synthwave_city` di tingkat bawaan HP; semua 27 program shader dikompilasi oleh driver ES 3.0 sungguhan dan target render dibuat; peringatan `SWC:` apa pun menggagalkan pemeriksaan (kontrol negatif: tanpa konversi versi, pemeriksaan gagal). CI menjalankannya sebagai job `gles3` (belum wajib). Hasil lokal: "GPU HIGH, MSAA 4x" di desktop dan "GPU MEDIUM" dengan UI sentuh; bingkai ES 3.0 sama dengan GL 3.3 (selisih terbesar 2/255 pada 0,06% piksel, dari percobaan awal). Varying terbanyak 14 dari minimum 15 vektor yang dijamin ES 3.0.

**Yang tidak terbukti, dan harus dicoba di HP:**

1. Bahwa driver GPU HP menerima konteks ES 3.0 dari raylib yang ditambal dan mengompilasi shader yang sama (Mesa bukan Adreno/Mali/PowerVR). Bila konteksnya gagal dibuat, aplikasi tidak mulai; bila target render gagal, kode turun ke renderer CPU.
2. Target HDR RGBA16F pada ES 3.0 memerlukan ekstensi `EXT_color_buffer_half_float` atau `float` (bagian inti ES 3.2); target yang tidak lengkap ditolak dan renderer CPU dipakai (peringatan `SWC: a WxH float render target is not complete` di logcat).
3. Kinerja dan panas di GPU HP: belum pernah diukur. "low" adalah bawaan; jika ringan, naikkan dengan V (high, medium) dan beri tahu angkanya. Termasuk di sini ambang pemeriksaan awal di atas: apakah 100 ms selama 1,5 detik (merangkak) atau 40 ms selama 2 detik (dengan skala render di batas bawah) memang berarti "terlalu lambat", dan apakah renderer CPU di HP itu memang lebih cepat.
4. Kontrol jari Synthwave City: kepekaan seret (0,0045 rad per piksel CSS, dihitung dari tinggi layar 400 piksel CSS), ukuran dan letak tombol huruf G V T B di kolom kanan, apakah jempol yang menahan layar untuk terbang sering menyentuh tombol, dan apakah ketuk ganda dengan toleransi 12 piksel CSS terasa pas. Satu-satunya pengujiannya sejauh ini: tes logic dengan jari skrip, `--smoke all`, dan tangkapan layar.

## Leaderboard online di Android

Dikerjakan di fase 5; **belum diuji di HP** (server asli tidak terjangkau dari lingkungan pengembangan, dan NDK belum pernah dijalankan di sana: CI yang pertama membangunnya). Transportnya sudah terpisah dari protokol (`LbnTransport`), server berupa HTTPS biasa, dan skor serta token disimpan di folder data pribadi aplikasi (`internalDataPath`). Yang khusus Android hanya dua: library TLS dan daftar sertifikat tepercaya.

**Dipilih: libcurl + mbedTLS (statis) + bundel CA Mozilla yang ditanam di aplikasi.**

| Opsi | Biaya | Risiko | Catatan |
|------|-------|--------|---------|
| libcurl + mbedTLS statis | hanya CMake (tanpa perl, tanpa paket sistem); sekitar 1,7 MB (program probe x86 lengkap; arm64 belum diukur) | rendah: kode `net_curl.c` yang sama dengan desktop | **dipilih** |
| libcurl + OpenSSL dibangun untuk arm64 | perl + make di CI; perkiraan beberapa MB lebih besar | sedang | sama dengan rilis Linux, tetapi langkah build lebih berat |
| JNI `HttpURLConnection` | tanpa library TLS; memakai penyimpanan sertifikat dan proxy sistem | tinggi: jalur kode berbeda, tidak bisa diuji di desktop atau CI | cadangan jika TLS/CA bermasalah |
| Cronet, BoringSSL | berat (C++/Go) | tinggi | ditolak |

Apa yang ada di repo sekarang:

1. **Build.** `cmake/ArcadeCurl.cmake` punya jalur `mbedtls` (FetchContent dengan URL + SHA-256, seperti curl; mbedTLS 3.6.8, jalur LTS) dan memilihnya otomatis di Android; opsi `ARCADE_CURL_TLS` (`AUTO`, `OPENSSL`, `SCHANNEL`, `MBEDTLS`) memilih manual, dan `MBEDTLS` juga jalan di Linux, itulah cara jalur Android dicoba tanpa HP. `FindMbedTLS.cmake` milik curl hanya butuh empat variabel (`MBEDTLS_INCLUDE_DIR`, `MBEDTLS_LIBRARY`, `MBEDX509_LIBRARY`, `MBEDCRYPTO_LIBRARY`; nama target CMake bisa dipakai sebagai pengganti jalur berkas). Di `app/CMakeLists.txt`, Android selalu memakai libcurl bawaan; preset `android-arm64` memakai `ARCADE_ONLINE=ON` dan `ARCADE_ONLINE_BUNDLE_CURL=ON`; program uji desktop (`test_online`, `arcade_online_probe`) tidak dibangun untuk Android. Library tetap statis, jadi `ALLOWED_NEEDED` di `tools/verify_apk.sh` tidak berubah (dan pemeriksaan itu tetap menangkap `libcurl.so` yang tak sengaja dinamis).
2. **Sertifikat.** Aplikasi NDK mungkin tidak boleh membaca folder sertifikat sistem (sumber saling bertentangan: Android 14 memindahkannya ke APEX conscrypt, `/apex/com.android.conscrypt/cacerts`), maka daftar akar Mozilla ditanam di aplikasi: `assets/certs/cacert.pem` (113 sertifikat, NSS `NSS_3_134_RTM`, MPL-2.0), dibuat ulang dengan `bash tools/update_ca_bundle.sh [tag NSS]` (hasilnya sama persis dari masukan yang sama; skrip memeriksa SHA-256 tarball curl yang dipakai). `app/net_curl.c` memuatnya dengan `arc_asset_load` dan memberikannya ke curl lewat `CURLOPT_CAINFO_BLOB` (dari memori, tanpa salinan). Berkas `$SSL_CERT_FILE` menggantikannya bila ada (konvensi OpenSSL; dipakai uji lokal). Bila tidak ada daftar sama sekali, permintaan HTTPS gagal seperti server tak terjangkau ("offline"): skor tidak pernah dikirim tanpa memeriksa sertifikat server. Daftar itu menua: perbarui sesekali dan bila ada CA besar yang dicabut kepercayaannya.
3. **Izin.** Manifest meminta `android.permission.INTERNET` dan tidak ada yang lain (izin "normal": tidak ada dialog). `tools/verify_apk.sh` sekarang mensyaratkan persis izin itu (tanpa INTERNET atau dengan izin lain: gagal), dan `tools/tests/test_build_apk.sh` memeriksa manifest di sumbernya.
4. **Lisensi.** `THIRD_PARTY_NOTICES.md`: curl, mbedTLS (Apache-2.0 atau GPL-2.0+; dipakai di bawah Apache-2.0), bundel CA Mozilla (MPL-2.0).

Yang sudah dicoba di Linux x86 (jalur TLS yang sama dengan Android, tanpa NDK):

- `net_curl.c`, probe, dan `test_online` terbangun dengan `-Werror` dan mbedTLS 3.6.8; `test_online` 8 dari 8 lulus; biner tanpa satu pun simbol OpenSSL dan tanpa library TLS dinamis.
- mbedTLS mem-parse ke-113 sertifikat bundel (tanpa yang dilewati).
- `bash tools/tests/test_online_tls.sh` menjalankan klien yang asli terhadap server HTTPS di localhost dengan sertifikat buatan sendiri: CA yang diberikan lewat `SSL_CERT_FILE` diterima dan permintaan sampai ke server; CA yang tidak dikenal (hanya daftar Mozilla di dalam program) ditolak dan **tidak ada** permintaan yang terkirim; nama yang tidak ada di sertifikat (`127.0.0.2`) ditolak dan tidak ada permintaan yang terkirim. Dua uji tolak itu sama pentingnya dengan yang pertama: membuktikan program benar-benar memeriksa lawan bicaranya. CI menjalankannya sebagai job `online-tls` (belum wajib).

**Yang tidak terbukti, dan harus dicoba di HP:**

1. Kompilasi silang NDK untuk curl dan mbedTLS (job `android` di CI yang pertama menunjukkannya) dan ukuran akhir `.so`.
2. Server asli (`arcade-leaderboard...workers.dev`): rantai sertifikatnya harus berakhir di salah satu dari 113 akar itu (rantai Google Trust Services atau Let's Encrypt, yang ada di daftar, jadi seharusnya baik).
3. Perilaku jaringan di HP: DNS dan IPv6 lewat `getaddrinfo`, berpindah Wi-Fi ke data seluler, mode hemat data, jeda sekitar puluhan milidetik saat jabat tangan TLS pertama (daftar 113 sertifikat di-parse sekali per koneksi baru, dan `net_poll` berjalan di jalur bingkai).
4. Uji di HP: tab Online muncul, nama pemain dengan papan ketik layar, kirim dan lihat skor; matikan jaringan lalu pastikan pesan "offline"; pasang tanggal yang salah untuk melihat kesalahan sertifikat (harus tampil offline, bukan mengirim tanpa pemeriksaan).

## Batasan dan pekerjaan lanjutan

- **Game `deferred/`:** logika dan tampilan sudah dibangun, tetapi kontrol sentuhnya belum dibuat (satu per satu, mulai dari yang paling sederhana; Beat Dodge dan Beat Catch adalah contoh cara meminta skema sentuh sendiri).
- **Bilah navigasi dan notch:** layar penuh memakai bendera jendela dasar; menyembunyikan bilah navigasi sepenuhnya dan memakai area di sekitar notch butuh JNI. Untuk sekarang, Android menahan konten di luar notch (kemungkinan ada pita hitam di sisi).
- **ABI lain** (x86_64 untuk emulator, armeabi-v7a): tambahkan preset dan folder `lib/<abi>/`; `versionCode` perlu skema per-ABI jika APK dipisah.
- **Play Store:** butuh AAB, `targetSdk` terbaru, dan kebijakan data; di luar cakupan sekarang.
- **Latar belakang:** raylib memblokir game selama aplikasi tidak fokus (suara dibisukan oleh `gfx_android.c`), dan game tidak menyimpan keadaan apa pun saat sistem menghentikan aplikasi; skor ditulis seperti di desktop.
