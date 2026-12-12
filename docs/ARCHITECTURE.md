# Arsitektur

## Layer

```
app/ (hub: menu, leaderboard, smoke runner)  ->  games/<id>/<id>_game.c (front-end raylib)  ->  core/gfx (helper raylib)  ->  raylib
                                                          |
                                                          v
                                  games/<id>/<id>_logic.c (C murni)  ->  core/src (C murni: rng, input, leaderboard, sandbox, sortlib, fx)
```

Panahnya tidak pernah berbalik: **kode murni tidak pernah meng-include raylib**. CMake memaksakannya (library `arcade_core` dan `game_<id>_logic` tidak di-link ke raylib) dan `tools/check_repo.sh` mengeceknya sekali lagi.

## Kontrak game (`core/include/arcade/game.h`)

Setiap game mengekspor satu `const GameDef game_<id>_def` yang berisi `play(const GameContext*)`. Hub memanggil `play`, yang menjalankan seluruh game loop dan mengembalikan `GameResult {score, finished}`. Hasil dengan `finished == true` ditulis ke `scores.txt` (dan dikirim ke leaderboard online kalau menyala); tidak ada game yang dikecualikan. Game yang punya beberapa mode atau level boleh mengisi `GameContext.board` (opsional, bisa `NULL`) dengan nama papan skor run itu, misalnya `Dodge / Bopeebo / normal`; hub lalu menyimpan dan meranking skornya hanya di papan itu (kunci `<id>:<papan>`, lihat "papan" di `leaderboard.h`). Game yang tidak mengisinya tetap satu papan per game, seperti sebelumnya.

Di dalam `play`, setiap game mengikuti loop yang sama:

```c
arcade_loop_begin(ctx);
while (arcade_loop_running()) {          // false saat ESC, window ditutup, atau max_frames (smoke)
    ArcadeInput in; arcade_poll(&in);    // keyboard/mouse ATAU input "monkey" berskrip saat smoke run
    xxx_step(&s, &in, ARC_DT);           // logic murni, step tetap 1/60 detik
    arcade_frame_begin(); ...draw...; arcade_frame_end();   // BeginDrawing + skala window; EndDrawing + snapshot PNG saat smoke run
    if (xxx_is_over(&s)) break;
}
```

## Ukuran window dan layar penuh

Window bisa berukuran apa saja (ditarik, dipaksa layar penuh oleh window manager, atau `F11`), tetapi semua layar tetap dirancang di satu **kanvas desain** tetap `ARC_SCREEN_W x ARC_SCREEN_H` (1280 x 720). `arcade_frame_begin()` memasang satu transformasi (geser lalu skala seragam) sehingga kanvas itu memenuhi window sebesar mungkin dan berada di tengah; sisa strip di dua sisi (kalau window bukan 16:9) tetap bagian window. Akibatnya:

- logic game, tata letak, dan test tidak berubah: koordinat tetap koordinat desain, dan mouse (`ArcadeInput.aim_x/aim_y`, `GetMousePosition()`) sudah dipetakan kembali ke koordinat desain;
- yang harus menjangkau tepi window (latar, grid, bar HUD, flash layar penuh) memakai `arcade_view_bounds()`, `gfx_backdrop()`, `gfx_hud()`, `gfx_band()`, `gfx_fill_below()`, bukan `0..ARC_SCREEN_W`;
- `BeginScissorMode()` bekerja dalam piksel window, jadi game memakai `arcade_scissor_begin()` yang menerima piksel desain;
- renderer yang mengisi window sendiri (adegan 3D Synthwave City) menggambar di antara `arcade_native_begin()` dan `arcade_native_end()`, tempat satu unit = satu piksel window;
- teks tetap tajam: tiap atlas font dirasterisasi pada ukuran sebenarnya di layar (ukuran desain x skala, dibulatkan ke 1/8) dan titik awal teks dibulatkan ke piksel window (`gfx_text.c`).

Matematikanya murni C dan diuji tanpa raylib (`core/include/arcade/view.h`, `core/src/view.c`, `tests/test_view.c`). Sisi raylib ada di `core/gfx/gfx.c` (`view_sync`, `arcade_frame_begin`).

## Registry game otomatis

`games/CMakeLists.txt` dan `deferred/CMakeLists.txt` sama-sama memanggil `arcade_discover_games()` (`cmake/ArcadeGame.cmake`), yang melakukan glob pada `<folder>/<id>/CMakeLists.txt` (folder berawalan `_` atau `.` dilewati). Masing-masing memanggil `arcade_add_game(...)`, yang membangun `game_<id>_logic` (murni), `game_<id>` (raylib), dan satu executable test per file test, lalu mencatat id-nya ke daftar `ARCADE_LISTED_IDS` (game di `games/`) atau `ARCADE_DEFERRED_IDS` (game di `deferred/`). `cmake/ArcadeRegistry.cmake` membuat `build/<preset>/generated/game_registry.c` dengan dua array: `g_arcade_games` (menu hub) dan `g_arcade_deferred` (game yang diparkir; kosong selama semua game ada di `games/`). `GameDef` tidak berubah, jadi sebuah game tidak tahu ia ada di folder yang mana. Hub me-link semua game dan mengurutkan tiap array berdasarkan `GameDef.order`, lalu id. Tidak ada yang perlu mengedit file bersama untuk menambah game atau memindahkannya antar-folder.

Menu hub menampilkan `g_arcade_games`, dan karena semua game ada di `games/`, seluruh daftar terbuka sejak awal: `app_sort_games()` membuka daftar sendiri saat `g_arcade_deferred` kosong. Isi `g_arcade_deferred` (kalau ada) baru ikut tampil lewat `arCade --all`. Test, smoke test (`--smoke all`), dan CI mencakup kedua folder. Detailnya ada di [DEFERRED.md](./DEFERRED.md).

## Satu game yang dipanggil langsung oleh hub: latar belakang kota

Registry membuat hub tidak perlu tahu game mana pun. Satu hal sengaja dikecualikan: `app/backdrop.c` menjalankan **Synthwave City** di belakang menu (latar belakang bawaan; sandbox dengan bak batu adalah pilihan lainnya). Hub memanggilnya lewat satu header kecil tanpa raylib, `games/synthwave_city/synthwave_city_session.h` (`swc_session_begin/update/draw/end`, dan `set_control` untuk menyerahkan kamera antara drone dan pemain). Header itu terjangkau dari `app/` karena setiap library `game_<id>` mengekspor foldernya sendiri sebagai include directory, jadi tidak ada aturan CMake tambahan selain pengecekan di `app/CMakeLists.txt` bahwa game `synthwave_city` memang terdaftar (di `games/` atau, kalau diparkir, `deferred/`).

Arah panah layer tidak berubah (`app/` memanggil front-end game, bukan sebaliknya), dan game itu tetap berjalan sendiri lewat `play()`. Sesi tamu memakai state dan lagunya sendiri, sedangkan tekstur renderer dipakai bersama dan dihitung referensinya (`swc_render_init/shutdown`), supaya memulai Synthwave City dari menu saat latar belakangnya masih hidup tidak membuat latar belakang kosong.

## Piramida testing

1. **Unit test** (`ctest`, kode murni, OS apa pun, tanpa raylib): aturan, determinisme, "setiap seed bisa diselesaikan", parser file, logika kirim-ulang leaderboard online dengan jaringan palsu (`tests/test_lbnet.c`), dan satu monkey test per game (ribuan input acak, invariant harus tetap terjaga).
2. **Sanitizer**: test yang sama dijalankan dengan ASan + UBSan (clang, Linux).
3. **Smoke run** (`arCade --smoke all`): tiap game dijalankan N frame dengan input berskrip dan mengekspor PNG; run dinyatakan gagal kalau ada game yang crash atau menggambar satu warna polos. Ada dua backend: CPU renderer milik raylib 6 (preset `headless`, tanpa GPU/window) dan window sungguhan di bawah `xvfb`.
4. **Cek kompilasi**: gcc (Linux), MinGW gcc (Windows), MSVC (tidak memblokir), `-Werror`.
   Yang tidak bisa dicek CI: apakah game-nya seru, atau output piksel yang persis.

## Catatan headless rendering

`PLATFORM=Memory` (raylib >= 6.0) merender ke framebuffer di memori. Hasil bacanya berformat BGRA dan terbalik secara vertikal (bottom-up), jadi `core/gfx/gfx.c:snapshot()` menormalkannya (hanya ketika `ARCADE_HEADLESS_BUILD` didefinisikan). Audio dinonaktifkan pada smoke run.

## File data

- `scores.txt` (di sebelah exe, atau `--data-dir`): satu baris `game|player|score|unix_time`; baris yang rusak dilewati. Kolom `game` adalah id game polos (`echo_maze`) atau kunci papan `<id>:<papan>` (`beat_dodge:Catch / Bopeebo / hard`); formatnya sama, kolomnya hanya boleh sampai 63 karakter (`LB_GAME_LEN`). Setiap percobaan yang selesai adalah satu baris (file ini juga riwayat), tetapi peringkat memakai satu baris terbaik per pemain per papan (`lb_top_best`, `lb_rank_of`). Satu papan menyimpan paling banyak `LB_MAX_PER_BOARD` (50) baris dan seluruh file paling banyak `LB_MAX_ENTRIES` (2000). Kalau penuh, yang dibuang lebih dulu adalah percobaan lama pemain yang sudah ia lampaui sendiri, baru skor terendah; kalau seluruh file yang penuh, barisnya diambil dari papan yang paling penuh, jadi game dengan skala skor kecil tidak tersingkir oleh game dengan skala besar. Format file tidak berubah. Nama terakhir juga dibaca dari sini (`lb_last_player`: pemain pada baris dengan `unix_time` terbaru) untuk mengisi layar nama saat hub dibuka, jadi tidak ada file konfigurasi tambahan, di desktop maupun Android; hanya permainan yang selesai yang meninggalkan baris, jadi nama yang belum pernah menyelesaikan satu permainan tidak diingat.
- `state.txt` (di folder data yang sama): satu-satunya file untuk semua yang diingat arCade selain riwayat skor: pilihan, token, antrean, dan progres game. Teks biasa, satu baris per fakta, dan kolom pertama adalah **pemilik** baris itu (`online|enabled|1`, `identity|<token>`, `outbox|...`, `cache|...`, `beat_dodge|slide|1`, `master_juggler|ANA|7`, `gritty_golf|andi_putra|1234|<hex>`). Aturannya ada di `core/include/arcade/state.h`: setiap pemilik hanya mengganti baris miliknya (`arc_state_store`), semua baris lain disalin apa adanya (termasuk baris yang tidak dikenal build ini, jadi build lama dan baru tidak saling menghapus), dan baris pemilik yang baru menempati tempat baris lamanya, jadi urutan file stabil. File ditulis ke `state.txt.tmp` dulu lalu dipindah ke tempatnya, jadi crash tidak meninggalkan setengah file; di Windows, kalau crash jatuh di antara menghapus file lama dan mengganti nama, `state.txt.tmp` yang lengkap (diakhiri baris `arcade|end`) dipakai pada pembacaan berikutnya. Baris lebih panjang dari `ARC_STATE_LINE_MAX` (1024) dilewati, tidak ada `malloc` (file dibaca baris demi baris), dan path kosong berarti "jangan sentuh disk" (smoke run dan tes). Satu fungsi, `arc_data_path`, menggabungkan folder data dan nama file, jadi tidak ada game yang menyalinnya lagi.
- File dari tata letak sebelumnya (`online.cfg`, `outbox.txt`, `online_cache.txt`, `identity.txt`, `beat_dodge_controls.txt`, `master_juggler_progress.txt`; `gritty_save_<nama>.dat` dan `.sent` per pemain, lihat di bawah) dipindahkan sekali oleh `arc_state_import` pada start pertama versi ini: hanya kalau pemiliknya belum punya baris (file `state.txt` menang), setiap baris yang berupa teks biasa dan tidak lebih panjang dari batas disalin apa adanya, dan file lama dihapus hanya setelah baris barunya dibaca ulang dan ternyata identik. File lama yang ada tetapi tidak berisi apa pun yang bisa dipakai meninggalkan satu baris kosong, jadi tetap dihitung sebagai jawaban (`online.cfg` yang kosong berarti "mati", bukan "belum ditanya"). Build lama tidak membaca `state.txt`; kalau pemain kembali ke build lama, pengaturan versi ini tidak terlihat olehnya (`scores.txt` tidak terpengaruh).
- Baris `online`, `identity`, `outbox`, `cache` di `state.txt` (leaderboard online): protokol, antrean, dan jadwal kirim ulang ada di `core/src/lbnet.c` (C murni, diuji dengan jaringan palsu), pilihan pemain di `app/online.c`, dan satu-satunya kode yang menyentuh jaringan di `app/net_curl.c` (libcurl). Baris `online` berisi pilihan pemain (`enabled|1` atau `enabled|0`). Fitur ini menyala secara bawaan: kalau baris itu belum ada, layar pemberitahuan muncul sekali di awal, sebelum ada yang terkirim, dan jawaban pemain disimpan di sini; isi yang bukan persis `enabled|1` dianggap mati, supaya baris yang rusak tidak menyalakan kembali apa yang sudah dimatikan; mematikan juga membuang skor yang masih mengantre. Baris `outbox` berisi skor yang belum terkirim, satu baris per (papan, pemain) dengan format yang sama seperti `scores.txt`; baris `cache` menyimpan tabel terakhir yang diterima dari server (`@papan|waktu|jumlah_pemain` lalu `peringkat|pemain|skor|waktu`); baris `identity` berisi token install dari server (jangan pernah dibagikan: `state.txt` karena itu tidak dimasukkan ke git, dan token yang dilupakan karena server tidak mengenalnya dihapus barisnya, bukan dikosongkan). Aturannya: game tidak pernah menunggu server. Skor ditulis ke outbox lebih dulu, dikirim satu per satu dari loop frame hub (`lbn_update` tidak pernah memblokir), dan dicoba lagi dengan jeda 30 dtk yang berlipat ganda sampai 15 menit kalau server tidak terjangkau; pengalihan (3xx) dan jawaban yang bukan format server dianggap "tidak terjangkau", jadi skor tidak pernah dibuang karenanya. Server hanya menyimpan skor terbaik tiap pemain per papan, jadi mengirim skor yang sama dua kali tidak berbahaya. Semua itu teks biasa dan bisa diubah siapa saja; yang memeriksa data adalah server, bukan klien. Server-nya (Cloudflare Worker + D1) ada di repositori terpisah, `arcade-leaderboard-server`, supaya repositori ini tetap C murni. Tanpa libcurl (opsi CMake `ARCADE_ONLINE`) game tetap dibangun dan tab Online menjelaskan bahwa build ini tidak mendukungnya. Build rilis membangun libcurl dari source dan menautkannya statis (`cmake/ArcadeCurl.cmake`; Schannel di Windows, OpenSSL statis di Linux); karena OpenSSL statis tidak punya lokasi CA yang cocok untuk semua distro, `net_curl.c` mencari file sertifikat CA saat program berjalan dan tidak pernah mengirim tanpa memeriksa sertifikat server. Leaderboard dibuka di tab Online kalau skor online menyala (`online_leaderboard_start` di `app/online.c`, pada game yang sedang dipilih di menu), kalau tidak di tab lokal. Protokolnya (teks dengan `|`, tanpa JSON) ditulis di komentar atas `core/include/arcade/lbnet.h`.
- Baris `beat_dodge` di `state.txt`: pilihan saklar SLIDE CONTROL milik Beat Dodge & Catch, `slide|1` atau `slide|0` (per instalasi, bukan per pemain). Yang hilang atau rusak berarti MATI (kontrol bawaan). Run headless dan smoke tidak pernah menyentuhnya.
- Baris `gritty_golf` di `state.txt`: progres Gritty Golf, **satu baris per pemain**: `gritty_golf|<kunci>|<terkirim>|<hex>`. `<kunci>` adalah nama pemain seperti pada nama file lama (huruf kecil dan angka, selain itu `_`: "Andi Putra" menjadi `andi_putra`, jadi ejaan dan tanda baca tidak membuat profil lain), `<terkirim>` skor terbaik yang sudah diserahkan ke hub (`sent_score`), dan `<hex>` 244 byte `SaveData` milik engine yang disalin ke `games/gritty_golf/gg/` (byte yang sama dengan isi `gritty_save_<nama>.dat` dulu, lengkap dengan checksum, dua digit hex per byte). Engine tidak lagi menulis file apa pun (jalur simpannya `""`, `gg/VENDORED.md` patch 2): adapter yang menyimpan, pada langkah yang sama dengan level selesai atau rekor membaik, dan saat game ditutup (untuk waktu bermain). Baris yang checksum, versi, atau panjangnya tidak cocok tidak pernah dipakai: pemain mulai dari awal dan simpanan berikutnya menggantikan baris itu; baris pemain lain dan baris yang tidak dikenal disalin apa adanya. Dibatasi 64 pemain (yang paling lama dilupakan). File lama `gritty_save_<nama>.dat` (dan `.sent`) dipindahkan per pemain, saat pemain itu pertama kali membuka game: file lama dihapus setelah baris barunya dibaca ulang dan identik, file lama yang rusak diganti nama menjadi `.bad` seperti dulu.
- `assets/beatmaps/*.txt`: file lagu (beat map) untuk Beat Dodge & Catch (formatnya didokumentasikan di `beat_dodge_logic.h`, lihat juga `docs/SONGS.md`).

## Asset di dalam executable

Seluruh isi `assets/` (font, suara, tekstur, lagu) ditambah `LICENSE` dan `THIRD_PARTY_NOTICES.md` dikompilasi ke dalam executable, sehingga rilis cukup satu file. `cmake/embed_assets.cmake` mengubah tiap file menjadi array byte C (`assets_data.c` di `build/<preset>/generated/`, dibuat saat build dan hanya dibuat ulang kalau ada asset yang berubah). Game tidak membuka file dengan `fopen`/`LoadTexture(path)`, melainkan meminta byte-nya lewat `arc_asset_load(ctx->assets_dir, "fonts/PoiretOne-Regular.ttf")` (`core/include/arcade/assets.h`) dan memberikannya ke fungsi `...FromMemory` milik raylib (`LoadImageFromMemory`, `LoadWaveFromMemory`, `LoadFontFromMemory`) atau ke parser (`bd_song_parse`, `Bmfont_Parse`).

`--assets-dir DIR` (isi `ctx->assets_dir`) hanya untuk development: kalau file ada di folder itu, file itulah yang dipakai; kalau tidak, dipakai salinan di dalam executable. Default-nya kosong (semua dari dalam executable). Teks lisensi bisa dibaca dengan `arCade --licenses`.

## Versioning

`ARCADE_VERSION` (variabel cache CMake) ditanam ke `arcade/version.h`; CI meneruskan `X.Y.Z` hasil perhitungan; build lokal memakai `git describe` atau `0.0.0-dev`. Ditampilkan di menu dan oleh `--version`.

## Keputusan utama

| Keputusan                                                | Alasan                                                                                                 |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| C99 murni, warning ketat (`-Werror`)                     | Syarat akademik (C prosedural); perilaku yang sama di GCC, Clang, dan MSVC.                            |
| raylib 6.2 yang di-pin lewat CMake `FetchContent`        | Setup otomatis dengan satu perintah di semua platform tanpa memasang library secara manual.            |
| Logic / front-end dipisah                                | Memungkinkan CI headless yang cepat, unit test tanpa GPU/display, dan backend rendering yang bisa diganti. |
| Simulasi deterministik (RNG PCG32, step tetap `1/60s`)   | Test yang bisa diprediksi, sistem replay (misalnya Ghost Loop), dan smoke run yang bisa direproduksi.  |
| Penemuan game otomatis (`games/<id>/`, `deferred/<id>/`) | Anggota tim bekerja di folder masing-masing tanpa konflik merge; memindah folder cukup untuk menampilkan atau menyembunyikan game (semua game kini di `games/`). |
| Git tag + Conventional Commits                           | Semantic versioning yang deterministik langsung dari riwayat commit, tanpa commit bump yang tidak perlu. |
| Audio disintesis lewat kode                              | Tidak ada masalah lisensi audio, dan tidak ada crash karena file aset yang hilang.                     |
