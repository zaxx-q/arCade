# Echo Maze - design brief

**Owner:** Member 2  **Folder:** `deferred/echo_maze/`  **Status:** selesai dirombak (6 level, sonar dengan baterai, pemburu yang mendengar ping, nyawa); angka keseimbangan baru diuji dengan bot, belum dengan manusia

## Hook
Layar hitam pekat. Spasi mengirim sonar ping: cincin yang melebar menerangi dinding yang ia capai, dan dinding itu tetap terlihat samar sebagai peta ingatan. Tapi suara berjalan ke dua arah: pemburu buta berkeliaran di labirin dan **berlari ke setiap ping yang mereka dengar**. Cari pintu keluar hijau di 6 level; sonar adalah matamu, sekaligus risikomu.

## Penjelasan sederhana
Bayangkan kamu berjalan di labirin gelap sambil membawa peluit yang baterainya terbatas. Setiap kali meniup peluit, gelombang suara menyebar dan "menyentuh" dinding yang terlihat langsung dari tempatmu berdiri. Dinding itu menyala terang 3 detik, lalu tinggal samar sebagai ingatan peta. Dinding di balik dinding lain tidak ikut menyala, sama seperti suara yang terhalang tembok.

Masalahnya, di labirin ada pemburu yang tidak bisa melihat tapi bisa mendengar. Kalau kamu ping, pemburu yang jalannya ke tempatmu cukup pendek (14 tile atau kurang) akan berlari ke titik itu. Jadi tiap ping adalah taruhan: kamu mendapat peta, tapi memanggil bahaya. Ping juga dibatasi baterai (1 ping = 1 muatan). Baterai tambahan tersembunyi di jalan buntu, dan baru terlihat setelah kamu ping atau berdiri dekat.

Di kode, labirinnya adalah tabel 2D (`wall[17][31]`) berisi 1 (dinding) atau 0 (lantai). Tabel itu dibuat dari seed oleh `carve` (recursive backtracking), sehingga labirin pasti sempurna: tepat satu jalan antara dua lantai mana pun, jadi pintu keluar pasti bisa dicapai. Pintu keluar adalah tile terdalam dari tile awal (hasil BFS). Pemburu berjalan di tabel yang sama memakai BFS: jalur terpendek ke tujuan, bukan menembus dinding.

Seperti game lain di proyek ini, aturan ada di `echo_maze_logic.c` (tanpa raylib, bisa di-test di terminal) dan tampilan ada di `echo_maze_game.c`.

**Kalau cuma punya 1 menit:** ada tiga fungsi inti. `wall_hit_distance` + `advance_ping` memutuskan dinding mana yang menyala dan kapan; `update_hunter` adalah mesin status pemburu (patroli, waspada, cari, kejar); `echo_maze_step` mengatur urutannya. Kalau perilaku terasa aneh, mulai dari tiga itu.

## Kontrol
- PC: WASD / panah untuk bergerak, **Spasi** untuk ping sonar.
- Layar sentuh: stick untuk bergerak, tombol aksi untuk ping (memakai `ArcadeInput.action_pressed`, tidak ada input baru).
- Menu menampilkan teks kontrol dari `GameDef.controls`.

## Aturan dan skor
**Tujuan:** capai tile pintu keluar di setiap level, 6 level. Menyelesaikan level 6 = menang.

**Level** (tabel `k_levels` di `echo_maze_logic.c`; ukuran selalu ganjil dan maksimal 31 x 17):

| Level | Ukuran | Pemburu | Baterai | Muatan awal | Kecepatan pemburu |
|-------|--------|---------|---------|-------------|-------------------|
| 1 | 15 x 9 | 0 | 2 | 9 | x1,00 |
| 2 | 21 x 11 | 1 | 3 | 7 | x1,00 |
| 3 | 25 x 13 | 2 | 4 | 7 | x1,00 |
| 4 | 31 x 15 | 2 | 4 | 6 | x1,10 |
| 5 | 31 x 17 | 3 | 5 | 6 | x1,10 |
| 6 | 31 x 17 | 4 | 6 | 6 | x1,15 |

Level 1 adalah tutorial: tidak ada pemburu. Labirin selalu di tengah layar (`ox`, `oy` dihitung dari ukurannya).

**Sonar:**
- Ping memakai 1 muatan (maksimal 9) dan punya jeda 1 detik. Muatan 0: Spasi hanya berbunyi "klik" (suara ditolak). Setelah 12 detik di 0 muatan, 1 muatan kembali sendiri, jadi kamu tidak pernah buntu selamanya.
- Cincin melebar 520 px/detik sampai jangkauan 720 px (18 tile). Dinding menyala 3 detik, lalu tinggal samar (`seen`) sebagai peta ingatan.
- Mendorong dinding juga menyalakannya, samar dan hanya 1,2 detik (tanpa ingatan), jadi meraba-raba jalan tanpa ping tetap mungkin.
- Baterai: +2 muatan, ada di jalan buntu yang jaraknya minimal 6 tile dari awal. Terlihat kalau terkena ping (garis pandang bebas) atau kalau jalan ke sana 3 tile atau kurang. Diambil dengan menginjaknya.
- Pintu keluar: tile terdalam dari awal. Terlihat dengan ping atau kalau jalan ke sana 3 tile atau kurang, lalu diingat di peta.

**Pemburu** (mesin status `em_HunterState`):

| Status | Perilaku | Kecepatan (px/detik, sebelum pengali level) |
|--------|----------|---------------------------------------------|
| `EM_PATROL` | jalan ke tile acak, lalu pilih tile lain | 55 |
| `EM_ALERT` | mendengar ping (jalur ke ping <= 14 tile), lari ke titik asal ping | 95 |
| `EM_SEARCH` | berdiri dan mendengarkan 4 detik, lalu kembali patroli | 0 |
| `EM_CHASE` | menyusuri jalur labirin ke pemain | 125 |

- Pemburu mulai mengejar kalau jalur ke pemain **3 tile atau kurang**. Ia berhenti 0,8 detik dulu ("memperhatikan kamu"): itu keunggulan start-mu untuk kabur.
- Pemburu yang mengejar menyerah (jadi `EM_SEARCH`) kalau jaraknya lebih dari 7 tile selama 2 detik berturut-turut.
- Pemburu **tidak terlihat**. Dua petunjuk: ping membuatnya terlihat 1,4 detik (kalau garis pandang bebas), dan langkah kakinya terdengar (riak merah tiap 0,45 detik) kalau jalur ke kamu 9 tile atau kurang. Detak jantung juga makin cepat saat pemburu dalam 12 tile.
- Pemburu muncul minimal `min(14, terdalam/2)` tile dari awal. Tertangkap kalau jarak pusat kurang dari 20 px.

**Nyawa:** mulai dengan 3 (maksimal 5). Tertangkap = kehilangan 1 nyawa, kembali ke tile awal, pemburu ditaruh ulang jauh dari awal, dan 2 detik kebal. Nyawa habis = game over (skor tetap dihitung). Selesai level 3 dan level 5 memberi +1 nyawa (selama belum 5).

**Skor** (skor berjalan, hanya naik): tiap level selesai memberi `max(100, 800 + 120 x level - 6 x detik) + 40 x muatan tersisa + 300 kalau tidak kehilangan nyawa di level itu`. Menang menambah `1500 + 300 x nyawa tersisa`. Skor yang sudah diraih tetap dihitung walau game over, dan itulah yang dikirim ke leaderboard.

Detail tambahan dari kode:
- Pemain mulai di tile (1, 1) di setiap level, bergerak 170 px/detik dengan tabrakan kotak (satu sumbu per satu, jadi meluncur di dinding).
- Posisi pemain dan pemburu disimpan dalam **piksel**; tile dihitung dengan `echo_maze_tile_of`.

## Cara kerja per frame
1. `arcade_poll(&in)` mengisi `ArcadeInput` (arah gerak dan `action_pressed`).
2. `echo_maze_step(&s, &in, ARC_DT)` berjalan dengan urutan ini:
   1. Kalau game sudah selesai (`won` atau `lost`), langsung keluar.
   2. Tambah `time` dan `level_time`; kurangi `ping_cooldown`, `exit_glow`, `invuln`, `reveal[][]` semua tile, dan `glow` semua baterai.
   3. `move_player`: gerak satu sumbu per satu. Kalau menabrak dinding, tile itu dinyalakan samar (`light_blockers`).
   4. `refresh_player_paths`: kalau pemain pindah tile, hitung ulang BFS dari tile pemain ke semua lantai (`pdist`). Semua jarak pemburu dibaca dari tabel ini.
   5. Kalau Space baru ditekan, `try_ping`: kalau jeda masih jalan, abaikan; kalau muatan 0, `denied_events++`; kalau tidak, `start_ping` (kurangi muatan, hitung kapan tiap dinding akan menyala, bangunkan pemburu yang bisa mendengar).
   6. Kalau cincin sedang melebar, `advance_ping` memperbesar radius dan menyalakan dinding, pintu keluar, baterai, dan pemburu yang baru dilewati cincin.
   7. `trickle_charge` (muatan kembali setelah 12 detik di 0) dan `update_pickups` (ambil baterai, kilau dekat, pintu keluar dekat).
   8. Kalau pemain di tile pintu keluar, `finish_level` (skor, nyawa bonus, level berikutnya atau menang), lalu keluar.
   9. `update_hunter` untuk tiap pemburu (status, jalan, langkah kaki).
   10. Kalau tidak sedang kebal dan ada pemburu di dalam 20 px, `catch_player` (nyawa berkurang, kembali ke awal, pemburu ditaruh ulang).
   11. Hitung `nearest_hunter` (jarak jalur pemburu terdekat) untuk detak jantung di front-end.
3. Front-end membandingkan penghitung kejadian (`ping_events`, `denied_events`, `battery_events`, `caught_events`, `level_events`, `steps` tiap pemburu) dengan nilai terakhir yang ia lihat di `react()`, lalu memutar suara, riak, getar layar, popup, dan banner. Jadi logic tidak perlu tahu apa-apa soal suara.
4. `draw`: dinding (terang, samar, atau ingatan), pintu keluar, baterai, pemburu (hanya saat blip), riak langkah, cincin ping, pemain, vignette, popup, banner level, HUD (baris atas memuat level, nyawa, muatan baterai, ping, waktu), dan layar akhir.
5. Kalau `echo_maze_is_over()` bernilai `true`, layar akhir tampil sebentar, lalu loop berhenti dan skor dikirim ke hub.

## Peta file
| File | Isinya | Edit di sini kalau ... |
|------|--------|------------------------|
| `echo_maze_logic.h` | Konstanta `EM_*`, enum `em_HunterState`, struct `echo_maze_LevelDef`, `echo_maze_Hunter`, `echo_maze_Item`, `echo_maze_State`, 4 fungsi publik + 6 helper yang dipakai bersama front-end dan test | menambah field state, level, atau konstanta |
| `echo_maze_logic.c` | Tabel level, generator (`carve`), BFS, sonar, gerak pemain, baterai, pemburu, nyawa, skor | mengubah aturan atau angka keseimbangan |
| `echo_maze_game.c` | Loop raylib, menggambar dinding/cincin/pemburu/HUD, suara sintetis, banner, layar akhir, `game_echo_maze_def` | mengubah tampilan, suara, atau teks menu |
| `tests/test_echo_maze.c` | 33 unit test (hanya logic) | menambah atau mengubah aturan |
| `CMakeLists.txt` | Mendaftarkan game ke build | menambah file `.c` atau test baru |
| `GAME.md` | Dokumen ini | aturan atau kode berubah |
| `AGENTS.md` | Instruksi untuk AI agent (tidak diterjemahkan) | jarang; ikuti aturan di file itu |

## Data penting (struct)
`echo_maze_State`: seluruh keadaan game. Hanya sudut kiri atas `mw x mh` dari tabel yang dipakai di level yang lebih kecil.

| Field | Tipe | Artinya |
|-------|------|---------|
| `wall[EM_H][EM_W]` | `uint8_t` | peta labirin: 1 = dinding, 0 = lantai. **Sumber kebenaran tunggal** untuk tabrakan, garis pandang, jalur pemburu, dan gambar |
| `reveal[][]` | `float` | sisa detik dinding itu terlihat terang (0 = gelap) |
| `seen[][]` | `uint8_t` | peta ingatan: 1 kalau dinding itu pernah terkena ping atau didorong |
| `ping_dist[][]` | `float` | untuk cincin yang sedang melebar: jarak saat dinding itu menyala, -1 = tidak akan menyala |
| `pdist[][]` | `int` | jarak jalur (jumlah tile) dari tile pemain ke setiap lantai, -1 = dinding |
| `mw`, `mh`, `ox`, `oy` | `int`, `float` | ukuran labirin level ini dan posisi piksel tile (0, 0) |
| `level` | `int` | 1 sampai `EM_LEVELS` |
| `start_tx/ty`, `exit_tx/ty` | `int` | tile awal dan pintu keluar |
| `player`, `ping_origin` | `Vec2` | posisi pemain dan titik asal ping (piksel) |
| `ping_r`, `pinging`, `ping_cooldown` | `float`, `bool`, `float` | radius cincin, apakah masih melebar, dan jeda |
| `charges`, `trickle` | `int`, `float` | muatan sonar dan detik di 0 muatan |
| `exit_glow`, `exit_seen`, `exit_near` | `float`, `bool`, `bool` | pintu keluar: menyala, sudah ditemukan, dan dekat |
| `items[]`, `item_count` | `echo_maze_Item` | baterai (`tx, ty, taken, seen, glow, glint`) |
| `hunters[]`, `hunter_count` | `echo_maze_Hunter` | pemburu (lihat di bawah) |
| `hunter_speed`, `nearest_hunter` | `float`, `int` | pengali kecepatan level dan jarak jalur pemburu terdekat |
| `lives`, `invuln`, `lost_life` | `int`, `float`, `bool` | nyawa, detik kebal, dan apakah nyawa hilang di level ini |
| `pings`, `time`, `level_time` | `int`, `float`, `float` | jumlah ping, detik total, dan detik di level ini |
| `score`, `won`, `lost` | `int`, `bool`, `bool` | skor berjalan dan akhir game |
| `*_events`, `last_*` | `int`, `Vec2`, `bool` | penghitung kejadian untuk front-end (suara, banner) |
| `rng` | `Rng` | pengacak deterministik: labirin, baterai, dan pemburu |

`echo_maze_Hunter`: `pos` (piksel), `tx, ty` (tile sekarang), `nx, ny` (tile tujuan berikutnya), `goal_x, goal_y`, `state`, `timer` (SEARCH: sisa detik; CHASE: lama terlalu jauh), `windup` (sisa detik berhenti setelah memperhatikanmu), `blip`, `step_timer`, `ripple`, `steps`, `dist` (jarak jalur ke pemain), `audible`.

## Fungsi-fungsi penting
| Fungsi | Tugas | Dipanggil dari |
|--------|-------|----------------|
| `echo_maze_init(s, seed)` | Mengisi state, nyawa awal, lalu membuat level 1 | `play_game()`, test |
| `echo_maze_begin_level(s, level)` | Kosongkan tabel, `carve`, pilih pintu keluar (tile terdalam), taruh baterai dan pemburu | `echo_maze_init`, `finish_level`, test |
| `echo_maze_step(s, in, dt)` | Satu langkah logic (lihat "Cara kerja per frame") | `play_game()` tiap frame, test |
| `echo_maze_is_over(s)` / `echo_maze_score(s)` | `won \|\| lost` dan skor berjalan | `play_game()`, HUD |
| `echo_maze_level_def(level)` | Satu baris tabel level | logic, front-end, test |
| `echo_maze_tile_center`, `echo_maze_tile_of`, `echo_maze_is_wall` | Konversi tile <-> piksel; di luar labirin dianggap dinding | logic, front-end, test |
| `echo_maze_los_clear(s, from, to)` | `true` kalau garis lurus tidak menyentuh dinding (titik sampel tiap 4 px) | sonar, pemburu terlihat, test |
| `echo_maze_path_distance(s, ax, ay, bx, by)` | Jarak jalur dalam tile (BFS), -1 kalau tidak ada | test, bot |
| `echo_maze_hunter_audible(tiles)` | Apakah pemburu sejauh itu terdengar (<= 9 tile) | logic, front-end, test |
| `carve(s, cx, cy)` (static) | Rekursif: tandai lantai, acak 4 arah, bongkar dinding ke sel tetangga yang belum dikunjungi lalu masuk ke sana; hanya di dalam `mw x mh`. Kedalaman maksimal 120 sel | `echo_maze_begin_level` |
| `bfs(s, sx, sy, dist)` (static) | Jarak jalur dari satu tile ke semua tile (antrian array tetap) | pemburu, jarak pemain, pintu keluar |
| `place_items`, `place_hunters` (static) | Baterai di jalan buntu >= 6 tile dari awal; pemburu >= `min(14, terdalam/2)` tile dari awal | `echo_maze_begin_level`, `catch_player` |
| `wall_hit_distance(s, from, tx, ty)` (static) | Jarak terdekat tempat ping menyentuh dinding itu: titik tepat di luar tiap sisi yang menghadap lantai (3 per sisi) dan tiap sudut; yang pertama dengan garis pandang bebas menang | `start_ping` |
| `start_ping` / `advance_ping` (static) | Mulai ping dan hitung waktu nyala tiap dinding; lalu lebarkan cincin tiap frame dan nyalakan yang baru dilewati | `try_ping`, `echo_maze_step` |
| `update_hunter`, `hunter_decide`, `hunter_move_speed` (static) | Mesin status pemburu, memilih tile berikutnya dengan BFS "menuruni bukit", dan kecepatan menurut status | `echo_maze_step` |
| `catch_player`, `finish_level` (static) | Akibat tertangkap dan selesai level | `echo_maze_step` |
| `try_ping`, `trickle_charge`, `update_pickups`, `light_blockers`, `move_player` (static) | Potongan kecil per aturan | `echo_maze_step` |

**Kenapa ping tidak pakai satu garis ke titik tengah tile (cara lama):** dinding di sisi lorong yang dilihat dari sudut miring terhalang dinding tetangganya, jadi tidak menyala. `wall_hit_distance` mengecek beberapa titik di luar sisi dinding yang menghadap lantai, dan itu yang membuat dinding lorong panjang menyala sampai ujung jangkauan.

## Angka yang bisa diutak-atik
| Konstanta | Nilai sekarang | File | Efek kalau diubah |
|-----------|----------------|------|-------------------|
| `k_levels[]` | tabel di atas | `echo_maze_logic.c` | ukuran (ganjil, <= 31 x 17), jumlah pemburu, baterai, muatan awal, kecepatan |
| `EM_W` / `EM_H` | `31` / `17` | `echo_maze_logic.h` | ukuran terbesar yang boleh ada di tabel; **harus ganjil** |
| `EM_TILE` | `40` px | `echo_maze_logic.h` | ukuran satu tile |
| `EM_MAX_CHARGES`, `EM_BATTERY_GAIN` | `9`, `2` | `echo_maze_logic.h` | isi baterai sonar dan hadiah satu baterai |
| `EM_PING_SPEED`, `EM_PING_RANGE`, `EM_PING_COOLDOWN` | `520` px/detik, `720` px, `1,0` detik | `echo_maze_logic.h` | kecepatan, jangkauan, dan jeda ping |
| `EM_REVEAL_TIME`, `EM_BUMP_TIME`, `EM_BLIP_TIME` | `3,0`, `1,2`, `1,4` detik | `echo_maze_logic.h` | lama dinding, dinding yang didorong, dan pemburu terlihat |
| `EM_TRICKLE_TIME` | `12` detik | `echo_maze_logic.h` | seberapa lama menunggu 1 muatan kembali |
| `EM_HEAR_TILES`, `EM_AUDIBLE_TILES` | `14`, `9` tile | `echo_maze_logic.h` | seberapa jauh pemburu mendengar ping dan seberapa jauh kamu mendengar langkahnya |
| `EM_NOTICE_TILES`, `EM_NOTICE_DELAY` | `3` tile, `0,8` detik | `echo_maze_logic.h` | jarak pemburu memperhatikanmu dan jeda sebelum ia lari |
| `EM_GIVE_UP_TILES`, `EM_GIVE_UP_TIME`, `EM_SEARCH_TIME` | `7` tile, `2,0`, `4,0` detik | `echo_maze_logic.h` | kapan pengejaran dihentikan dan lama mencari |
| `EM_GLINT_TILES` | `3` tile | `echo_maze_logic.h` | baterai dan pintu keluar terlihat tanpa ping dari jarak jalur ini |
| `EM_START_LIVES`, `EM_MAX_LIVES`, `EM_INVULN_TIME` | `3`, `5`, `2,0` detik | `echo_maze_logic.h` | nyawa dan kebal setelah tertangkap |
| `PLAYER_SPEED`, `PLAYER_R` | `170` px/detik, `10` px | `echo_maze_logic.c` | kecepatan dan setengah lebar kotak tabrakan pemain |
| `HUNTER_PATROL_SPEED`, `HUNTER_ALERT_SPEED`, `HUNTER_CHASE_SPEED` | `55`, `95`, `125` px/detik | `echo_maze_logic.c` | kecepatan pemburu (dikali pengali level) |
| `MIN_SPAWN_TILES`, `MIN_BATTERY_TILES` | `14`, `6` tile | `echo_maze_logic.c` | jarak minimal pemburu dan baterai dari awal |
| `FOOTSTEP_TIME`, `LOS_STEP` | `0,45` detik, `4` px | `echo_maze_logic.c` | jeda langkah kaki dan ketelitian garis pandang |
| rumus skor (angka langsung di `finish_level`) | `800 + 120 x level - 6 x detik` (min `100`), `40` per muatan, `300` bersih, menang `1500 + 300 x nyawa` | `echo_maze_logic.c` | keseimbangan skor |
| nyawa bonus (di `finish_level`) | setelah level 3 dan 5 | `echo_maze_logic.c` | kemurahan hati game |

### Keseimbangan (hasil bot, 200 seed per bot)
Angka ini dari bot buatan di luar repo (bukan manusia, jadi hanya perkiraan kasar). Bot tidak mendengar dan tidak berpikir seperti manusia, jadi **kemungkinan besar terlalu pesimis**; mereka hanya berguna untuk melihat arah dan untuk menolak ide yang jelas buruk. Waktu satu level dibatasi 300 detik oleh bot ("macet").

| Bot | Menang | Skor rata-rata | Level terjauh yang dicapai |
|-----|--------|----------------|----------------------------|
| sneaky (tahu labirin, tidak ping, lari dari pemburu yang terdengar) | 8% | 4473 | L1 100%, L2 100%, L3 93%, L4 67%, L5 56%, L6 27% dari 200 run |
| careful (ping di persimpangan, tidak ping saat pemburu terdengar, lari) | 0% | 2244 | 77% sampai L3, 24% sampai L4, 9% sampai L5 |
| reckless (ping tiap bisa, lari) | 0% | 1347 | 20% sampai L3, nyaris tidak ada sampai L4 |
| blind (seperti careful tapi tidak pernah lari) | 0% | 1572 | 15% sampai L3 |
| greedy (tahu labirin, tidak ping, tidak lari) | 0% | 2012 | 33% sampai L3 |

Apa yang bisa dibaca dari angka itu:
- Level 1 selalu selesai (tidak ada pemburu); ia mengajarkan sonar.
- Urutan bot masuk akal: yang tahu labirin dan lari (sneaky) jauh lebih baik daripada yang ping sembarangan (reckless) atau tidak pernah lari (blind, greedy). Artinya **ping sembarangan dihukum** dan **lari menyelamatkan**, sesuai tujuan desain.
- Percobaan terkendali "pengejaran": seorang pelari yang tahu labirin, pemburu mulai 3 tile di belakang, batas 45 detik. Pemburu menyerah pada 70% sampai 78% percobaan (rata-rata sekitar 3,3 detik setelah mulai), dan menangkap pada 18% sampai 28%. Jadi kabur dari pengejaran **mungkin tapi tidak pasti**. Kecepatan kejar 125 px/detik (pemain 170) dan aturan menyerah (7 tile selama 2 detik) dipilih dari percobaan ini.
- Pengukuran sonar (`wall_hit_distance`): dari dinding yang bagian sisinya terlihat langsung, 98,7% menyala (cara lama: sekitar 52%).

**Yang tidak bisa diukur di sini:** rasa bermain di HP, apakah detak jantung dan riak langkah cukup memberi peringatan, dan apakah 3 nyawa terlalu pelit atau murah hati bagi manusia. Kalau terlalu sulit: naikkan muatan awal, turunkan `HUNTER_CHASE_SPEED`, atau naikkan `EM_GIVE_UP_TIME` dan kurangi `EM_GIVE_UP_TILES`. Kalau terlalu mudah: kurangi baterai di `k_levels`, kecilkan `EM_HEAR_TILES` tidak dianjurkan (ping jadi tidak berisiko), lebih baik tambah pemburu. Angka ini baru perkiraan, tolong main sendiri dan laporkan.

## Cara menjalankan dan menguji
```bash
# test logic saja (tanpa raylib, ~1 detik)
cmake --preset logic && cmake --build --preset logic && ctest --preset logic -R "^echo_maze\."

# main game-nya
cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade

# smoke run headless: jalankan game 300 frame dan simpan screenshot PNG
cmake --preset headless && cmake --build --preset headless && build/headless/bin/arCade --smoke echo_maze --frames 300 --out smoke-out
```

Test memakai fungsi pembantu `corridor_map` (lorong lurus buatan tangan di baris 1 dan 5), `put_hunter`, `stand_on`, `press_ping`, dan `run_steps`, supaya tiap aturan bisa diuji di peta kecil yang bisa dibayangkan.

| Test | Menjaga aturan apa |
|------|--------------------|
| `test_every_level_is_a_perfect_maze` | Semua 6 level, banyak seed: border dinding, semua lantai terhubung, jumlah lantai = sel + lorong (tidak ada loop), ukuran sesuai tabel |
| `test_the_exit_is_the_deepest_tile` | Pintu keluar tidak pernah lebih dekat dari tile lain ke awal |
| `test_path_distance` | Jarak jalur BFS benar di peta lorong buatan tangan (12 tile, dua arah, 0 untuk diri sendiri); -1 untuk dinding, di luar labirin, dan lorong lain yang tertutup |
| `test_same_seed_same_maze_and_run` | Seed dan input sama menghasilkan hasil sama; seed beda labirin beda |
| `test_tile_and_pixel_conversions` | `tile_center` dan `tile_of` saling membalik; di luar labirin dianggap dinding; labirin tiap level muat di layar di bawah HUD |
| `test_levels_get_harder` | Tabel level: jumlah pemburu dan luas labirin tidak menurun, baterai dan muatan dalam batas; level 1 tanpa pemburu, 9 muatan, 15 x 9 |
| `test_batteries_and_hunters_are_placed_sensibly` | Jumlah baterai, pemburu, dan muatan sesuai tabel; baterai di jalan buntu, bukan di pintu keluar, >= 6 tile dari awal |
| `test_player_cannot_enter_walls` | Menekan tiap arah selama 4 detik tidak membuat pemain masuk dinding |
| `test_pushing_a_wall_lights_it_dimly_for_a_moment` | Mendorong dinding menyalakannya samar 1,2 detik, tanpa ingatan |
| `test_ping_lights_every_visible_wall_in_a_long_corridor` | Lorong 13 tile: semua 26 tile dinding yang berbatasan dengannya menyala (termasuk dinding ujung dan di belakang pemain), sedangkan dinding di balik dinding tetap gelap (bug "tidak semua dinding menyala") |
| `test_ping_does_not_reach_past_its_range` | Dinding di luar 720 px tidak menyala |
| `test_ring_timing_and_map_memory` | Dinding menyala saat cincin sampai, bukan lebih awal; sesudah padam tetap tercatat di `seen` |
| `test_ping_costs_a_charge_and_waits_for_the_cooldown` | 1 muatan per ping, jeda 1 detik, satu ping per tekan |
| `test_no_ping_without_charges_and_one_trickles_back` | Muatan 0: tidak ada ping, ada suara ditolak; setelah 12 detik 1 muatan kembali |
| `test_batteries_give_charges_up_to_the_cap` | +2 per baterai, tidak melewati 9, baterai hanya bisa diambil sekali |
| `test_batteries_show_when_pinged_or_close_but_not_through_walls` | Baterai terlihat lewat ping dengan garis pandang atau dalam 3 tile jalur, bukan menembus dinding |
| `test_the_exit_shows_when_pinged_or_close` | Hal yang sama untuk pintu keluar |
| `test_sight_lines` | `los_clear` benar di lorong dan di balik dinding |
| `test_ping_alerts_only_hunters_that_can_hear_it` | Hanya pemburu dalam 14 tile jalur yang jadi `EM_ALERT` dan menuju titik ping |
| `test_a_hunter_close_by_notices_you_and_a_far_one_does_not` | Pemburu mengejar pada jarak jalur <= 3, tidak pada jarak 5; `dist` dan `nearest_hunter` benar |
| `test_a_noticing_hunter_freezes_before_it_runs` | Setelah memperhatikanmu, pemburu diam 0,8 detik (keunggulan start) |
| `test_a_chasing_hunter_gives_up_when_you_get_away` | Pada 1 detik masih mengejar; setelah 2 detik di atas 7 tile ia mencari |
| `test_a_chasing_hunter_follows_the_path_and_catches_you` | Pemburu 3 tile jalur dari pemain yang diam memperhatikan, berjalan lewat lorong, dan menangkapnya dalam 4 detik (nyawa -1) |
| `test_being_caught_costs_a_life_and_puts_you_back_safely` | Nyawa -1, posisi tangkap dicatat, kembali ke awal, pemburu dikirim >= 14 tile jauhnya, `lost_life` aktif; selama kebal pemburu di atasmu tidak melakukan apa-apa, dan setelahnya menangkap lagi |
| `test_no_lives_left_is_game_over_and_keeps_the_score` | Nyawa 0: `lost`, `is_over`, skor yang sudah diraih tidak hilang |
| `test_footsteps_are_audible_only_when_a_hunter_is_close` | Terdengar hanya dalam 9 tile jalur |
| `test_a_ping_lets_you_see_a_hunter_for_a_moment` | Pemburu terlihat 1,4 detik setelah cincin melewatinya, hanya dengan garis pandang |
| `test_finishing_a_level_scores_and_builds_the_next` | Selesai level = skor tepat sesuai rumus (`last_level_score`, `last_level_seconds`, bonus bersih), `level_events`, level +1, ukuran, pemburu, dan muatan sesuai tabel, `level_time` mulai lagi |
| `test_level_score_has_a_floor_and_loses_the_clean_bonus` | Skor level minimal 100; kehilangan nyawa menghapus bonus 300 |
| `test_extra_lives_after_levels_3_and_5_up_to_the_cap` | +1 nyawa setelah level 3 dan 5, maksimal 5 |
| `test_finishing_level_six_wins_with_a_bonus` | Level 6 selesai = menang, bonus `1500 + 300 x nyawa` |
| `test_monkey_is_safe_on_every_level` | Input acak di semua level: pemain tidak keluar grid atau masuk dinding, tidak ada NaN |
| `test_a_whole_run_with_hunters_stays_finite` | Satu run panjang dengan pemburu: posisi dan jarak tetap sah, skor tidak turun |

Selain test di atas, 20 mutasi kecil pada logic (ubah satu angka atau baris, lalu jalankan test) diuji dengan skrip di luar repo: 20 dari 20 terdeteksi oleh test. Satu calon mutasi lain, "jangkauan ping diabaikan", ternyata mutan setara (tidak mengubah perilaku) karena jangkauan dijaga dua kali, di `wall_hit_distance` dan di akhir cincin.

## Jebakan dan hal yang perlu diingat
- **Ukuran labirin harus ganjil.** Generator bekerja di kisi koordinat ganjil; tiap baris `k_levels` dan `EM_W` / `EM_H` harus ganjil dan tidak lebih besar dari 31 x 17 (test memeriksa). Ukuran terbesar sudah pas dengan layar 1280 x 720.
- Posisi pemain dan pemburu disimpan dalam **piksel**; pakai `echo_maze_tile_center` dan `echo_maze_tile_of` untuk konversi. Labirin tidak mulai di (0, 0): ia di tengah layar lewat `ox`, `oy`.
- **Jangan ping tanpa memikirkan pemburu.** Hanya pemburu yang jalur ke titik pingnya <= 14 tile yang mendengar. Pemburu dihitung lewat **jalur** (BFS), bukan jarak lurus, jadi pemburu di balik dinding tipis tidak mendengar.
- Pemburu yang mengejar tidak bisa dibangunkan lagi oleh ping (ia sudah tahu di mana kamu).
- Setelah tertangkap, pemburu ditaruh ulang jauh dari awal dan kamu kebal 2 detik. Tanpa itu kamu tertangkap berulang-ulang di tile awal.
- `EM_PING_COOLDOWN` (1 detik) hanya mencegah ping beruntun; biaya sebenarnya adalah muatan. Kalau mengubah satu, pikirkan yang lain.
- Cincin hanya **mengumumkan** waktu: kapan dinding menyala sudah dihitung di `start_ping` (`ping_dist`), `advance_ping` hanya membandingkan dengan radius. Kalau radius dan jarak dihitung dengan cara berbeda, dinding bisa menyala sebelum cincin sampai.
- Sampel garis pandang tiap 4 px lebih teliti tapi lebih berat: `start_ping` memeriksa tiap dinding dengan banyak sampel sekali per ping (bukan tiap frame).
- `DrawPoly` tidak mengisi warna di renderer software headless (CI). Front-end memakai segitiga; garis dan lingkaran aman.
- Bot hanya proxy: mengukur arah keseimbangan, **bukan** rasa bermain di HP atau di tangan manusia.
- Menu menampilkan kontrol dari `GameDef.controls`; kalau kontrol berubah, ubah teks itu juga.
- Game ini `order = 20`.

## Langkah implementasi (Implementation steps)

### Prioritas dari diskusi tim
- [x] **Ping tidak menyalakan semua dinding di jalurnya** (belum yakin apakah ini memang disengaja). **Keputusan: itu kekurangan, sudah diperbaiki.** Yang disengaja hanya dinding di balik dinding tidak menyala (garis pandang); yang tidak disengaja adalah dinding sisi lorong yang gagal menyala karena hanya satu garis ke titik tengah tile. Perbaikannya: `wall_hit_distance` mengecek 3 titik di luar tiap sisi yang menghadap lantai dan titik di tiap sudut, dan memakai yang terdekat dengan garis pandang bebas. Pengukuran dengan harness sementara: 98,7% dinding yang sisinya terlihat langsung kini menyala (sebelumnya sekitar 52%). Pilihan (b) di catatan lama, sinar ke banyak arah, **tidak dipilih**: sinar dengan jarak sudut tetap (misalnya 1,5 derajat) melewatkan dinding lorong yang jauh dan miring, yang justru dibetulkan perbaikan ini. Test `test_ping_lights_every_visible_wall_in_a_long_corridor` menjaganya. Karena lebih banyak dinding menyala, keseimbangan dijaga lewat baterai dan pemburu, bukan dengan melemahkan sonar.
- [x] **Bikin lebih seru** (tidak ada hal lain selain kabur dari labirin). **Keputusan: ya, dan trade-off-nya ada di inti game.** Ping sekarang punya biaya nyata: setiap ping memakai muatan dan **dibunyikan ke pemburu** yang berlari ke arahnya. Ditambah baterai di jalan buntu (alasan menjelajah), 6 level yang makin besar, 3 nyawa, jeda 0,8 detik sebelum pengejaran (supaya adil), langkah kaki dan detak jantung (peringatan tanpa melihat), serta peta ingatan. Usul "jangkauan memendek makin banyak ping" **diganti** dengan muatan terbatas: sama-sama membuat ping mahal, tapi lebih mudah dimengerti dan diuji.

### Langkah dari design awal
- [x] 1. Level dan tingkat kesulitan: 6 level dengan labirin lebih besar (ganjil, <= 31 x 17), pemburu, baterai, muatan awal dan kecepatan dalam tabel `k_levels`. Batas waktu dan "jangkauan makin pendek" tidak dipakai: diganti muatan baterai dan nyawa (lihat keputusan di atas).
- [x] 2. Musuh yang berburu lewat suara: array of struct `echo_maze_Hunter` dan jalur BFS di grid labirin. Pemburu menuju titik asal ping yang didengar; tambahan dari diskusi: status patroli, mencari, dan mengejar, jeda 0,8 detik setelah memperhatikanmu, dan menyerah kalau kamu cukup jauh.
- [x] 3. Visual lebih bagus di `echo_maze_game.c`: dinding yang memudar jadi peta ingatan, cincin ping bergaris tiga, riak langkah kaki, kilau baterai dan pintu keluar, vignette, tanda "!" saat pemburu memperhatikanmu, flash merah dan getar layar saat tertangkap, banner tiap level.
- [x] 4. Suara: ping, "klik" saat muatan habis, baterai, langkah, detak jantung, peringatan, tertangkap, selesai level, menang, kalah; semua disintesis dengan `gfx_make_tone()` dan dijaga `arcade_audio_ready()`.
- [x] 5. Test: satu test per aturan (33 test, daftar di atas).

## Pseudocode (untuk laporan)
```
PROSEDUR carve(x, y)            // rekursif
    tandai (x, y) sebagai lantai
    UNTUK SETIAP arah dalam urutan acak
        JIKA sel dua langkah di arah itu masih dinding DAN di dalam labirin MAKA
            bongkar dinding di antaranya
            carve(sel itu)
AKHIR PROSEDUR

PROSEDUR start_ping()
    muatan <- muatan - 1
    UNTUK SETIAP dinding
        jarak <- jarak terdekat ke titik di luar sisinya yang terlihat langsung dari pemain
    UNTUK SETIAP pemburu
        JIKA jalur ke pemain <= 14 tile DAN bukan sedang mengejar MAKA
            status <- WASPADA; tujuan <- tile pemain
AKHIR PROSEDUR

PROSEDUR advance_ping()
    radius <- radius + kecepatan * dt
    UNTUK SETIAP dinding DENGAN jarak <= radius
        nyalakan 3 detik dan catat di peta ingatan
    JIKA cincin melewati pintu keluar, baterai, atau pemburu DAN garis pandang bebas MAKA
        tampilkan (pemburu hanya 1,4 detik)
AKHIR PROSEDUR

PROSEDUR update_hunter()
    JIKA bukan KEJAR DAN jalur ke pemain <= 3 DAN pemain tidak kebal MAKA
        status <- KEJAR; diam 0,8 detik
    JIKA KEJAR DAN jalur ke pemain > 7 selama 2 detik MAKA status <- CARI (4 detik) lalu PATROLI
    JIKA sedang tidak diam MAKA
        pilih tile tetangga dengan jarak BFS ke tujuan paling kecil
        bergerak ke sana dengan kecepatan menurut status
AKHIR PROSEDUR

PROSEDUR step(input, dt)
    kurangi semua timer
    gerakkan pemain; hitung ulang jarak jalur jika pindah tile
    JIKA Space ditekan DAN jeda habis MAKA
        JIKA muatan > 0 MAKA start_ping() JIKA TIDAK bunyi "klik"
    JIKA cincin aktif MAKA advance_ping()
    ambil baterai, isi muatan, kilau dekat
    JIKA pemain di pintu keluar MAKA
        skor <- skor + skor level; JIKA level 6 MAKA menang JIKA TIDAK level berikutnya
        selesai
    UNTUK SETIAP pemburu: update_hunter()
    JIKA tidak kebal DAN ada pemburu dalam 20 px MAKA
        nyawa <- nyawa - 1; JIKA nyawa = 0 MAKA kalah JIKA TIDAK kembali ke awal, pemburu ditaruh ulang
AKHIR PROSEDUR
```

## Flowchart (untuk laporan)
```mermaid
flowchart TD
    A([Mulai]) --> B["buat level 1: carve rekursif, baterai, pemburu"]
    B --> C{"loop masih jalan?"}
    C -- tidak --> Z([Kembalikan skor])
    C -- ya --> D[baca input]
    D --> E["gerakkan pemain, hitung jarak jalur"]
    E --> F{"Space ditekan dan jeda 0?"}
    F -- ya --> G{"ada muatan?"}
    G -- ya --> H["ping: muatan -1, bangunkan pemburu yang mendengar"]
    G -- tidak --> I[bunyi klik]
    F -- tidak --> J{"cincin aktif?"}
    H --> J
    I --> J
    J -- ya --> K["lebarkan cincin, nyalakan dinding yang terlihat langsung"]
    J -- tidak --> L["ambil baterai"]
    K --> L
    L --> M{"pemain di pintu keluar?"}
    M -- ya --> N{"level 6?"}
    N -- ya --> Z
    N -- tidak --> O["skor level, nyawa bonus, buat level berikutnya"] --> C
    M -- tidak --> P["update tiap pemburu: patroli, waspada, cari, kejar"]
    P --> Q{"pemburu menyentuh pemain?"}
    Q -- tidak --> R[gambar frame] --> C
    Q -- ya --> S["nyawa -1"]
    S --> T{"nyawa 0?"}
    T -- ya --> Z
    T -- tidak --> U["kembali ke awal, pemburu ditaruh ulang, kebal 2 detik"] --> R
```

## Konsep kuliah yang dipakai
| Konsep (Pertemuan) | Di mana (file : fungsi) |
|--------------------|-------------------------|
| Input/output (2) | `arcade_poll` membaca `ArcadeInput`; HUD, banner, dan popup memakai `snprintf` di `echo_maze_game.c` |
| Tipe data dan pseudocode (3) | `float` untuk posisi dan waktu, `int` untuk skor dan jarak jalur, `bool`; pseudocode dan flowchart di dokumen ini |
| Operator (4) | rumus skor level, perbandingan jarak jalur (`<= EM_HEAR_TILES`), pengali kecepatan level |
| Percabangan (5) | `try_ping`, `update_hunter` (status pemburu), `catch_player`, `finish_level` |
| Perulangan (6) | loop bersarang atas semua tile di `start_ping`, `advance_ping`, `bfs`; loop atas pemburu di `echo_maze_step` |
| Array dan string (9) | `wall[][]`, `reveal[][]`, `seen[][]`, `pdist[][]`, `hunters[]`, `items[]`, tabel `k_levels[]`, `k_level_hint[]` |
| Pointer (10) | `echo_maze_State *s` dan `echo_maze_Hunter *h` dikirim ke fungsi aturan; `const echo_maze_State *` untuk fungsi yang hanya membaca |
| Fungsi (11) | fungsi kecil per aturan: `try_ping`, `trickle_charge`, `update_pickups`, `catch_player`, `finish_level`, dan helper murni `echo_maze_path_distance`, `echo_maze_hunter_audible` |
| Rekursif dan fungsi matematika (12) | `carve` (rekursif); `sqrtf` lewat `vec2_dist`, `floorf` di `echo_maze_tile_of` |
| File, struct, enum (13) | `echo_maze_State`, `echo_maze_Hunter`, `echo_maze_LevelDef`, `enum em_HunterState` |
| Pencarian (14) | BFS (`bfs`) untuk jarak jalur, pintu keluar (nilai maksimum jarak), dan arah pemburu |
