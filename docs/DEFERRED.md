# Folder `deferred/` (tempat parkir game)

Semua game arCade sekarang ada di `games/`, dan menu hub **menampilkan semuanya sejak awal**. Folder `deferred/` tetap ada, tetapi kosong (hanya berisi `CMakeLists.txt`): ia dipertahankan sebagai tempat parkir untuk game yang untuk sementara perlu disembunyikan dari menu tanpa menghapus kode, test, dan dokumentasinya.

## Dua folder, satu kontrak

| Folder | Tampil di menu hub? | Dibangun, di-test, di-smoke-test? | Isi saat ini |
| --- | --- | --- | --- |
| `games/<id>/` | Ya, sejak hub dibuka | Ya | 18 game (urutan menu mengikuti `GameDef.order`, lalu id) |
| `deferred/<id>/` | Tidak (hanya dengan `arCade --all`) | Ya | kosong |

Struktur folder, `GameDef`, aturan di `games/AGENTS.md`, dan pengecekan `tools/check_repo.sh` sama persis untuk keduanya. `GameDef` tidak tahu ia berada di folder yang mana; keputusan itu dibuat CMake saat registry dibuat (lihat [ARCHITECTURE.md](./ARCHITECTURE.md), bagian "Registry game otomatis").

## Hub mendeteksinya sendiri

`app_sort_games()` (`app/main.c`) mengurutkan isi `games/` ke daftar menu dan isi `deferred/` ke daftar tersendiri.

| Keadaan | Menu hub |
| --- | --- |
| `deferred/` tidak punya game (keadaan sekarang) | Daftar **sudah terbuka penuh sejak awal**: semua game tampil dalam satu daftar yang bisa digulir, tanpa pembatas, tanpa menunggu apa pun. |
| Ada game di `deferred/` | Menu hanya menampilkan isi `games/`. Game yang diparkir ikut tampil di bawah pembatas "archive" hanya kalau hub dijalankan dengan `arCade --all`. |

Tidak ada konfigurasi: cukup memindahkan folder lalu menjalankan ulang CMake.

## Menyembunyikan atau memulihkan sebuah game

Pindahkan foldernya, lalu konfigurasi ulang CMake:

```sh
git mv games/echo_maze deferred/echo_maze        # sembunyikan dari menu
git mv deferred/echo_maze games/echo_maze        # tampilkan di menu
cmake --preset logic                             # registry dibuat ulang
```

Tidak ada file lain yang perlu diedit. `id` game tidak berubah, jadi skor yang sudah tersimpan di `scores.txt` tetap valid dan format leaderboard tidak berubah. Setelah memindahkan, perbarui jalur di dokumen yang menyebut game tersebut (`grep -rn "games/<id>" .`) dan tabel game di `README.md`.

## Synthwave City: game di menu yang juga menjadi latar belakang hub

`synthwave_city` ada di `games/` dan tampil di menu seperti game lain. Hub juga memakainya sebagai **latar belakang hidup**: game yang sama (kota, lalu lintas, terbang, tur drone, lagu, HUD) berjalan di belakang menu sebagai "tamu" di dalam loop hub. Kodenya tidak diduplikasi; hub memanggil API kecil di `games/synthwave_city/synthwave_city_session.h`.

| Keadaan | Yang terjadi |
| --- | --- |
| Menu tampil | Drone terbang sendiri (mode tur). Lagu diputar pelan. Menu, tombol "switch to sandbox", dan hint tombol tampil di atas kota. |
| Klik di latar belakang (di luar panel menu) | Seluruh menu **hilang** dan kamera diberikan ke pemain. Game dimainkan seperti biasa: WASD terbang, seret mouse untuk menoleh, klik kanan boost, roda mouse atur kecepatan, Spasi tur on/off, 1-6 sudut pandang, T suasana, M bisukan lagu. Klik yang menyembunyikan menu tidak dihitung sebagai "seret", jadi tur drone tetap jalan sampai pemain benar-benar memakai kontrol. |
| `Esc` saat terbang | Menu **muncul lagi** dan kontrol kembali ke menu (panah/Enter/L/N bekerja seperti biasa). Drone mengambil alih kamera lagi dari posisi terakhir. `Esc` yang sama tidak keluar dari hub; baru `Esc` berikutnya, saat menu tampil, yang keluar. |
| Tombol kecil di kanan atas (atau tombol `B`) | Menukar latar belakang antara kota dan **sandbox** (simulasi pasir dengan bak batu). Tombol ini hanya ada saat menu tampil. |
| Memulai game lain dari menu | Lagu kota dijeda selama game itu berjalan, dan dilanjutkan saat kembali ke hub. |

Hanya latar belakang yang sedang tampil yang dijalankan. Karena itu bak di sandbox tidak bisa terisi selama kota yang tampil.

Karena `app/backdrop.c` bergantung pada game ini, **foldernya harus ada** (boleh di `games/` atau `deferred/`; CMake berhenti dengan pesan jelas kalau tidak ada). Game `synthwave_city` yang dimainkan dari menu memakai state dan lagunya sendiri, terpisah dari salinan di latar belakang.

## Perintah CLI

| Perintah | Hasil |
| --- | --- |
| `arCade --list` | game di menu (isi `games/`) |
| `arCade --list --all` | sama, ditambah game yang diparkir di `deferred/` (diberi tag `[deferred]`; saat tidak ada, hasilnya sama dengan `--list`) |
| `arCade --all` | menjalankan hub dengan game yang diparkir sudah ada di menu (untuk pengembangan dan demo) |
| `arCade --smoke all` | smoke test semua game (termasuk yang diparkir), preview layar hub (kota, sandbox, dan keadaan terbang), cek bak sandbox (`hub_tub`), dan cek serah-terima kamera kota (`hub_city`) |

Preview `hub_parked` dan `hub_parked_end` menggambar daftar dengan pembatas "archive" memakai empat game terakhir sebagai pengganti, supaya tampilan itu tetap teruji walaupun tidak ada game yang benar-benar diparkir.

## Bak batu di latar belakang sandbox

Bak batu di sisi kanan sandbox (`core/include/arcade/vault.h`, `core/src/vault.c`; kode murni tanpa raylib, diuji di `tests/test_vault.c`) dulu membuka arsip game. Sekarang semua game sudah ada di menu, jadi bak ini tidak lagi membuka apa pun di daftar. Mengisinya penuh sekarang menyalakan kembang api, dan bak itu bisa diisi lagi.

- `vault_build()` menggambar bak di grid sandbox: dinding kiri dan kanan, lantai, dan bagian dalam yang dikosongkan.
- `vault_progress()` menghitung sel pasir dan air di dalam bak dibagi kapasitas yang dibutuhkan (`VAULT_OPEN_SHARE`, 90%), dibatasi 0..1.
- `vault_update()` dipanggil tiap frame. Saat progres mencapai 1, ia memanggil `vault_open_now()` (membuang dua sel lantai di tengah), menambah `fills`, dan mengembalikan `true` hanya pada tick itu. Selama bak terbuka, pasir yang dituang tidak dihitung lagi.
- Setelah `VAULT_REARM_TICKS` (420 tick, sekitar 7 detik) bak terbuka itu ditutup lagi oleh `vault_close()`: seluruh bagian dalam disapu kosong dan dua sel lantai dipasang kembali sebagai batu. Setelah itu bak bisa diisi dari awal, dan `fills` menghitung berapa kali bak sudah penuh.
- `app/backdrop.c` menjawab tick "penuh" itu dengan kembang api (`core/fx`, satu ledakan tiap 15 tick selama 150 tick) di atas bak. Di bawah bak ada pengukur isi dan teks kecil: "fill the tub", "full!", lalu "filled N time(s)". Saat bak penuh, menu menampilkan pesan "tub full! filled N time(s)" selama 4 detik (`AppState.tub_toast`). Kembang api dan pengukur hanya berjalan di latar belakang sandbox yang sedang tampil.
- `app/smoke.c` (`run_tub_check`, keluarannya diawali `hub_tub`) memastikan bak tidak terisi sendiri dalam 6000 frame, terisi kalau dituangi pasir, pesannya datang tepat satu kali, kembang apinya hidup, bak menutup lagi setelah 700 frame tanpa tangan, dan bisa terisi untuk kedua kalinya. Preview `hub_tub_full` menyimpan tampilannya sesaat setelah bak penuh.

## Cakupan CI dan test

- `cmake` membangun dan mendaftarkan test kedua folder, jadi `ctest --preset logic` menjalankan semua test game.
- `check_repo.sh`, `format.sh`, dan `gen_raylib_subset.sh` memindai `games/` dan `deferred/`.
- Workflow GitHub tidak diubah. Pengecekan jumlah game di CI (`arCade --list` dibandingkan dengan jumlah folder di `games/`) tetap cocok karena semua game ada di `games/`.
