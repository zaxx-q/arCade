# Rilis (Releasing)

## Cara kerja versi
- Tag `vMAJOR.MINOR.PATCH` adalah satu-satunya sumber kebenaran. **Tidak ada workflow yang meng-commit** kenaikan versi (itu akan memicu dirinya sendiri lagi dan bentrok dengan PR kalian).
- Setiap push ke `main` (hasil merge-commit sebuah PR), `release.yml` menjalankan pengecekan **lengkap**, lalu `tools/next_version.sh` menentukan kenaikan versi dari pesan commit sejak tag terakhir:

  | Judul commit/PR | Kenaikan |
  |-----------------|----------|
  | `feat!: ...`, `refactor(core)!: ...`, atau baris `BREAKING CHANGE:` | major |
  | `feat: ...` / `feat(scope): ...` | minor |
  | selain itu (`fix`, `docs`, `chore`, teks bebas) | patch |
  | `[skip release]` di mana saja pada commit terbaru | tidak ada rilis |

  Level tertinggi yang menang. Rilis pertama adalah `v0.1.0`.
- Setelah itu build Linux dan Windows dirilis sebagai **satu file executable** masing-masing (`arCade-vX.Y.Z-linux-x86_64` dan `arCade-vX.Y.Z-windows-x86_64.exe`; tanpa zip/tar, karena `assets/` dan teks lisensi sudah dikompilasi ke dalam program), `SHA256SUMS.txt` ditambahkan, dan GitHub Release dengan release notes otomatis dipublikasikan. Pengguna Linux perlu `chmod +x` setelah mengunduh (GitHub tidak menyimpan izin eksekusi).
- Build Android ikut dirilis sebagai `arCade-vX.Y.Z-android-arm64.apk` (ditandatangani dengan kunci rilis dari secret repository; lihat [ANDROID.md](ANDROID.md)). Selama job Android belum terbukti hijau, ia **tidak menahan** rilis: tanpa APK, Linux dan Windows tetap terbit dan ringkasan `publish` memberi peringatan.
- Sebelum diunggah, setiap executable disalin sendirian ke folder kosong dan dijalankan dengan `--licenses`: ini membuktikan teks lisensinya memang ada di dalam file. Job `smoke` di `checks.yml` melakukan hal yang sama untuk `--smoke all`, jadi font, suara, tekstur, dan lagu yang tidak ikut terkompilasi akan menggagalkan CI.
- Jalankan manual: **Actions -> Release -> Run workflow**: `bump` (auto/patch/minor/major), `prerelease`, `dry_run` (membangun semuanya tanpa mempublikasikan apa pun). Bump manual mengabaikan `[skip release]`.

## Setup repository sekali saja (lakukan manual di GitHub)
1. Buat repository di **akun pribadi kamu** (jatah menit Education plan berlaku untuk pemilik repo; private tidak masalah sampai pengumpulan).
2. Push `main`. Settings -> General -> Pull Requests: izinkan **hanya merge commit** (squash dan rebase dinonaktifkan agar seluruh history commit tersimpan), dan default ke judul PR.
3. Settings -> Actions -> General: izinkan actions dan reusable workflows; Workflow permissions: **read repository contents** (job rilis meminta izin write sendiri).
4. Settings -> Branches (atau Rulesets): lindungi `main`: wajibkan pull request, wajibkan status check **`CI OK`**, blokir force push. (Repo private butuh plan yang mendukung branch protection: GitHub Pro lewat Education mendukungnya.)
5. Label: buat `full-ci` (PR dengan label ini juga menjalankan jalur lengkap).
6. Android: buat kunci rilis dan simpan sebagai secret `ARCADE_KEYSTORE_B64`, `ARCADE_KEYSTORE_PASSWORD` (opsional `ARCADE_KEY_ALIAS`, `ARCADE_KEY_PASSWORD`) dan variable `ARCADE_KEY_SHA256` (langkah di [ANDROID.md](ANDROID.md#kunci-penandatangan-rilis-sekali-saja)). Simpan cadangan keystore di luar repository: kunci yang hilang berarti semua pengguna harus uninstall sebelum bisa memperbarui.
7. Jalankan Actions -> Android -> Run workflow sekali (kunci sekali pakai, APK keluar sebagai artifact), lalu pasang di HP.
8. Jalankan Actions -> Release dengan `dry_run = true` sekali untuk melihat semua job lolos sebelum rilis sungguhan pertama.

## Leaderboard online di rilis
Setiap rilis membawa tab Online. Supaya game tetap jalan di komputer yang hanya punya library desktop, libcurl **tidak diambil dari sistem**: ia dibangun dari source dan ditautkan statis (`cmake/ArcadeCurl.cmake`, dipakai lewat `-DARCADE_ONLINE=ON -DARCADE_ONLINE_BUNDLE_CURL=ON` di `release.yml`).
- **Windows:** TLS lewat Schannel (bagian dari Windows, sertifikat dari penyimpanan sertifikat Windows). Tidak ada OpenSSL dan tidak ada DLL tambahan; janji "tanpa DLL tambahan" tetap berlaku.
- **Linux:** OpenSSL ditautkan statis (runner perlu `libssl-dev`, yang menyertakan `libssl.a` dan `libcrypto.a`). Lokasi file sertifikat CA berbeda di tiap distro, jadi `app/net_curl.c` mencarinya saat game berjalan: `$SSL_CERT_FILE`, lalu lokasi umum Debian/Ubuntu, Fedora/RHEL, openSUSE, Alpine, dan FreeBSD. Kalau tidak ada, tab Online tampil offline: skor **tidak pernah** dikirim tanpa memeriksa sertifikat server.
- **Android:** TLS lewat mbedTLS yang dibangun dari source (`ARCADE_CURL_TLS=AUTO` memilihnya di Android) dan ditautkan statis; sertifikat tepercaya ikut di dalam program (`assets/certs/cacert.pem`), karena sebuah aplikasi tidak bisa mengandalkan folder sertifikat HP. Manifest meminta INTERNET dan hanya itu; `tools/verify_apk.sh` memeriksanya.
- `ON` berarti dependensi yang hilang **menggagalkan build**, bukan rilis diam-diam tanpa tab Online. Setelah build, job rilis memeriksa bahwa binary berisi kode online dan tidak bergantung pada libcurl/OpenSSL (Linux: `ldd`) atau DLL yang bukan milik Windows (Windows: `lib*.dll`, `zlib*.dll`).
- PR juga memeriksanya: job `linux` membangun konfigurasi yang sama (`build/bundled`, tanpa membangun raylib) dan `windows-mingw` memakainya untuk build penuh. `windows-msvc` memakai `-DARCADE_ONLINE=OFF`.
- **Dry-run:** perubahan pada langkah build rilis harus dicoba dengan `dry_run = true` sebelum merge.

### Menaikkan versi curl
1. Ubah `ARCADE_CURL_VERSION` dan `ARCADE_CURL_SHA256` **bersamaan** di `cmake/ArcadeCurl.cmake` (hash dari `sha256sum` file `.tar.xz` di https://github.com/curl/curl/releases), dan baca ulang opsi CMake versi barunya (nama opsi curl bisa berubah antarversi).
2. Ganti teks lisensi curl di `THIRD_PARTY_NOTICES.md` dengan isi `COPYING` dari tarball itu, disalin persis.
3. Jalankan Release dengan `dry_run = true`.

### Menaikkan versi mbedTLS (Android)
1. Ubah `ARCADE_MBEDTLS_VERSION` dan `ARCADE_MBEDTLS_SHA256` **bersamaan** di `cmake/ArcadeCurl.cmake` (hash dari `sha256sum` file `.tar.bz2` di https://github.com/Mbed-TLS/mbedtls/releases; tetap di jalur 3.6 LTS sampai ada alasan pindah) dan perbarui versinya di `THIRD_PARTY_NOTICES.md`.
2. Jalankan `bash tools/tests/test_online_tls.sh` (membangun curl + mbedTLS di Linux dan mencobanya terhadap server lokal), lalu Android dan Release `dry_run = true`.

### Memperbarui daftar sertifikat tepercaya (Android)
Daftar akar Mozilla di `assets/certs/cacert.pem` menua: sertifikat baru muncul dan CA yang dicabut kepercayaannya dihapus. Jalankan `bash tools/update_ca_bundle.sh <tag NSS terbaru>` (tag di https://github.com/nss-dev/nss/tags; skrip membuat berkas yang sama persis dari masukan yang sama), periksa perubahan berkas itu, dan tulis tag barunya di `THIRD_PARTY_NOTICES.md`. Lakukan ini sesekali (misalnya tiap rilis minor) dan segera bila ada CA besar yang dicabut. Aplikasi yang daftarnya terlalu tua akan menolak server yang memakai CA baru, sehingga tab Online tampil offline.

## Menaikkan job yang tidak memblokir
`windows-msvc` dan `smoke` memakai `continue-on-error: true`. Setelah keduanya hijau beberapa kali berturut-turut, hapus baris itu di `.github/workflows/checks.yml` supaya mereka ikut memblokir.

Job Android punya dua tempat yang sama: di `ci.yml` job `android` belum masuk `needs` milik `ci-ok` (tambahkan setelah hijau; begitu juga `gles3` dan `online-tls`, pemeriksaan GPU ES 3.0 dan TLS Android yang berjalan di Linux), dan di `release.yml` job `publish` punya `if:` yang membiarkan rilis jalan tanpa APK (hapus `if:` itu supaya Android wajib). Lakukan keduanya hanya setelah satu run Android hijau **dan** rilis `dry_run` dengan kunci rilis berhasil.

## Portabilitas rilis Linux
Build Linux berjalan di runner Ubuntu tertua yang masih disediakan (`ubuntu-22.04` di `release.yml`) supaya binary-nya cukup butuh glibc yang lebih lama. Saat GitHub menghentikan image itu, pindah ke yang tertua berikutnya.
