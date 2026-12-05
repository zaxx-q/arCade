# Time Shooter - design brief

**Owner:** Member 1  **Folder:** `deferred/time_shooter/`  **Status:** selesai dirombak (4 jenis musuh, wave, Stasis, pickup, combo, waktu yang mengalir halus)

## Hook
Gaya Superhot: **waktu hanya bergerak saat kamu bergerak** (atau baru saja menembak). Kalau diam, musuh dan peluru membeku, jadi setiap langkah adalah sebuah keputusan. Sekarang ada tombol darurat: **Stasis** (Space) membekukan dunia *sepenuhnya*, bahkan saat kamu berjalan, supaya kamu bisa menata posisi dan membidik dengan bebas.

## Penjelasan sederhana
Bayangkan tombol pause yang dikendalikan oleh gerakanmu sendiri. Selama kamu menahan tombol gerak, dunia berjalan normal: musuh mengejar, peluru melesat. Begitu kamu berhenti, dunia nyaris berhenti total (jalan di 4% kecepatan normal). Di saat itu kamu bebas berpikir, membidik, lalu bergerak lagi.

Di balik layar, semuanya diatur oleh **satu angka** bernama `time_scale`. Nilainya naik cepat ke `1.0` saat pemain bergerak atau baru menembak, turun lebih lambat ke `0.04` (`TS_IDLE_SCALE`) saat pemain diam, dan **`0` saat Stasis aktif**. Karena nilainya naik-turun halus (fungsi `time_shooter_ease_scale`), time bar di layar sekarang menunjukkan nilai sungguhan, dan satu ketukan tombol gerak sesaat menggerakkan dunia sedikit saja ("scrubbing" seperti menggeser video). Pemain selalu bergerak dengan waktu asli (`dt`), sedangkan musuh, peluru, pickup, dan combo memakai "waktu dunia": `wdt = dt * time_scale`. Itu satu-satunya trik di game ini.

Di atas trik itu ada permainan yang lengkap:
- **4 jenis musuh**: Chaser (pengejar lurus), Dasher (berhenti, menunjukkan garis, lalu menerjang), Shooter (menjaga jarak dan menembakkan peluru yang *menggantung* saat dunia beku), Brute (besar, 3 nyawa).
- **Wave**: tiap wave punya banner, pertempuran, lalu jeda santai tempat kamu memungut pickup.
- **Amunisi terbatas** yang hanya terisi ulang saat dunia berjalan, jadi diam terus tidak menyelamatkanmu.
- **Pickup**: Stasis, Shield, dan peluru tembus (Pierce).
- **Combo**: bunuh musuh beruntun untuk pengali skor sampai x5.

Kodenya dibagi dua. `time_shooter_logic.c` berisi semua aturan dan **tidak** memakai raylib, jadi bisa di-test lewat terminal dalam hitungan detik. `time_shooter_game.c` hanya membaca input, memanggil `time_shooter_step()` tiap frame, lalu menggambar hasilnya (plus efek: partikel, getaran layar, angka skor melayang, suara). Aturan salah, cari di logic. Tampilan salah (warna, efek, HUD), cari di `_game.c`.

**Kalau cuma punya 1 menit:** semua yang bergerak selain pemain harus dikali `wdt`, bukan `dt`. Kalau tidak, hook "waktu berhenti saat diam" rusak.

## Kontrol
- **PC:** WASD / panah untuk bergerak. Mouse untuk membidik, klik kiri untuk menembak (cooldown 0,25 detik; tembakan yang keluar membuat waktu berjalan 0,2 detik). **Space = Stasis** (butuh charge).
- **HP (Android):** stick kiri bawah = gerak, jari kedua di mana saja = bidik + tembak, tombol aksi kanan bawah = Stasis. Skema sentuh bawaan (`TOUCH_SCHEME_STICK`) tidak diubah.

## Aturan dan skor
- Sentuh musuh atau peluru musuh = game over, kecuali kamu punya **Shield** (lihat bawah).
- **Waktu:** `time_scale` mengejar target dengan "easing": naik cepat (konstanta waktu 0,05 detik), turun lebih lambat (0,12 detik), dan mendarat *tepat* di 1,0 atau `TS_IDLE_SCALE`. Target = 1 saat bergerak, saat `burst` (baru menembak), dan saat banner/jeda antar wave; target = 0,04 saat diam; **0 langsung (tanpa easing) saat Stasis**.
- **Stasis:** Space memakai 1 charge (mulai dengan 1, maksimal 3), berlangsung 2,5 detik waktu asli. Selama itu dunia tidak maju sama sekali walau kamu berjalan; peluru yang kamu tembak menggantung di udara dan baru melesat setelah Stasis habis. Hanya bisa dipakai saat pertempuran (bukan saat banner/jeda). Awas: kamu tetap bergerak dengan waktu asli, jadi menabrak musuh yang membeku tetap membunuhmu. Jam spawn juga berhenti total selama Stasis.
- **Amunisi:** 6 peluru. Tiap tembakan memakai 1. Terisi 1 per 0,5 detik *waktu dunia* (jadi harus bergerak untuk mengisi). Kosong = klik kosong (`dry_events`), tanpa tembakan dan tanpa `burst`.
- **Musuh** (tabel `time_shooter_enemy_radius` / `time_shooter_enemy_hp`):

  | Jenis | Radius | Nyawa | Perilaku |
  |-------|--------|-------|----------|
  | Chaser | 12 | 1 | mengejar lurus, 70-110 px/detik |
  | Dasher | 11 | 1 | jalan pelan (50 px/detik). Begitu jarak < 300 px: WINDUP 0,55 detik (berhenti, arah *dikunci*, garis terlihat), DASH 0,4 detik pada 560 px/detik lurus sejauh `TS_DASH_LENGTH` (224 px), RECOVER 0,7 detik, ulang |
  | Shooter | 12 | 1 | menjaga jarak 270-330 px dari pemain, menembak peluru (240 px/detik) ke posisi pemain *saat itu* tiap 2,0 detik waktu dunia (makin cepat per wave, minimal 1,1) |
  | Brute | 22 | 3 | lambat (55 px/detik), mematikan saat disentuh, berkedip putih saat kena |

  Semua kecepatan jalan dikali `time_shooter_wave_speed(wave)` = `1 + 0,04 * (wave - 1)`.
- **Peluru musuh** memakai `ts_Bullet` dengan `from_enemy = true` dan mengikuti `wdt`: saat kamu diam, peluru menggantung di udara dan kamu bisa menyelinap di antaranya. Peluru kamu yang menabrak peluru musuh menghancurkan keduanya (+10 poin).
- **Wave** (tabel `WAVES` di logic, 6 baris, lalu baris terakhir diulang makin besar): W1 hanya chaser (7), W2 + dasher, W3 + shooter, W4 + brute, W5-W6 campuran. Di luar tabel jumlah naik 18% per wave dan jeda spawn makin rapat (minimal 0,45 detik). Alur: **BANNER** (1,2 detik waktu asli, tidak ada spawn) -> **FIGHT** (antrean di-spawn dengan jeda waktu dunia, maksimal 24 musuh hidup sekaligus) -> bila semua sudah muncul dan semuanya mati: bonus `250 * nomor wave` + pickup pasti muncul -> **INTERMISSION** (3 detik waktu asli, waktu berjalan normal, tidak ada spawn) -> wave berikutnya.
- **Anti-camping:** jam spawn tidak pernah lebih lambat dari 25% waktu asli (`SPAWN_REAL_RATE`). Jadi pemain yang diam terus tetap didatangi musuh baru di tepi layar (4x lebih lambat). Tanpa aturan ini, bot yang tidak pernah bergerak dan hanya menembak bisa hidup 10 menit lebih; sekarang mati di sekitar menit ke-5 sampai ke-7.
- **Pickup** (maks. 4 di layar, hilang setelah 12 detik waktu dunia; muncul pasti saat wave selesai, bergantian Stasis -> Shield -> Pierce, dan 6% di setiap kill): **Stasis** +1 charge (maks. 3), **Shield** 1 perisai (maks. 1), **Pierce** +6 peluru tembus (maks. 12; satu peluru tembus mengenai sampai 3 musuh, dan tetap memakai 1 amunisi).
- **Shield:** kontak mematikan berikutnya (musuh atau peluru musuh) diserap: perisai habis, kebal 1 detik waktu asli, dan **shockwave** radius 130 px membunuh musuh di dalamnya (Brute hanya kehilangan 1 nyawa lalu terdorong keluar) serta menghapus peluru musuh. Kematian shockwave dihitung sebagai kill (combo).
- **Combo:** kill yang berjarak kurang dari 1,8 detik *waktu dunia* membentuk rantai. Pengali kill berikutnya = `min(5, 1 + chain / 3)`. Poin per kill = 100 * pengali (Brute 250 * pengali).
- **Skor** (`time_shooter_score`) = `points + (int)world_time`, dengan `points` = poin kill + bonus wave + 10 per peluru musuh yang ditembak jatuh. Skor tidak pernah turun.

## Cara kerja per frame
Satu frame di `play_game()` (`time_shooter_game.c`) berjalan seperti ini:

1. `arcade_poll(&in)` mengisi `ArcadeInput`: arah gerak (`move_x`, `move_y`), posisi mouse/jari (`aim_x`, `aim_y`), tombol tembak (`fire`, `fire_pressed`), dan tombol aksi (`action_pressed`).
2. `time_shooter_step(&s, &in, ARC_DT)` dipanggil. `ARC_DT` selalu 1/60 detik. Di dalamnya, urutannya:
   1. Kalau `over` sudah `true`, langsung keluar.
   2. **Bagian waktu asli:** `move_player`; `cooldown`, `burst`, `invuln`, `stasis_left` dikurangi `dt`; `try_stasis` (Space); `try_fire` (menembak, memakai amunisi); `update_wave_clock` (banner dan jeda dihitung dengan waktu asli).
   3. **Tentukan kecepatan dunia:** `update_time_scale` (Stasis -> 0 langsung; selain itu easing ke target), lalu `wdt = dt * time_scale` dan `world_time += wdt`.
   4. **Bagian waktu dunia (semua memakai `wdt`):** `update_spawns` (hanya saat FIGHT); tiap musuh `update_enemy` (chaser/brute mengejar, dasher mesin 4 fase, shooter jaga jarak + menembak); `separate_enemies` (musuh bertumpuk saling dorong); `update_bullets` (gerak, lalu peluru pemain vs musuh dan vs peluru musuh); `check_player_contacts` (dicek *setiap* langkah, bahkan saat `wdt = 0`, karena pemain bisa berjalan ke musuh yang membeku); `update_pickups`; `update_ammo`; timer combo.
   5. `check_wave_cleared`: kalau antrean kosong dan tidak ada musuh hidup, beri bonus, munculkan pickup, mulai INTERMISSION.
3. Front-end membandingkan penghitung kejadian (`kills`, `hit_events`, `pickup_events`, `wave_events`, ...) dengan nilai terakhir yang ia lihat, lalu memicu partikel, getaran layar, angka skor melayang, dan suara (`react()`).
4. `arcade_frame_begin()`, lalu menggambar backdrop (grid berjalan dengan *waktu dunia*, jadi ikut membeku), tint Stasis, pickup, garis dasher, musuh (bentuk berbeda per jenis, jejak gerak hanya saat benar-benar bergerak), peluru, pemain (cincin jam saat Stasis, heksagon saat ada Shield), garis bidik putus-putus saat dunia beku, partikel, popup skor, time gauge, amunisi, charge, combo, banner, dan HUD.
5. Saat mati, game masih berjalan sekitar 1,3 detik dalam slow-motion (hanya front-end) sebelum hasil (`score`, `finished`) dikembalikan ke hub. Esc saat masih hidup mengembalikan `finished = false` (tidak dicatat).

## Peta file
| File | Isinya | Edit di sini kalau ... |
|------|--------|------------------------|
| `time_shooter_logic.h` | Enum (`ts_Kind`, `ts_Phase`, `ts_PickupKind`, `ts_WaveState`), struct (`ts_Enemy`, `ts_Bullet`, `ts_Pickup`, `ts_Wave`, `time_shooter_State`), konstanta publik `TS_*`, dan fungsi publik | menambah field state, jenis musuh, atau fungsi publik |
| `time_shooter_logic.c` | Semua aturan: gerak pemain, easing waktu, Stasis, amunisi, 4 jenis musuh, peluru, pickup, shield, combo, wave, skor, plus konstanta angka keseimbangan | mengubah aturan atau angka keseimbangan |
| `time_shooter_game.c` | Loop raylib, menggambar, partikel, getaran layar, popup, suara (`gfx_make_tone`), HUD, dan `game_time_shooter_def` | mengubah tampilan atau teks di menu |
| `tests/test_time_shooter.c` | Unit test (hanya logic) | menambah atau mengubah aturan |
| `CMakeLists.txt` | Mendaftarkan game ke build lewat `arcade_add_game(...)` | menambah file `.c` atau test baru |
| `GAME.md` | Dokumen ini | aturan atau kode berubah (jaga pseudocode, flowchart, tabel konsep tetap cocok) |
| `AGENTS.md` | Instruksi untuk AI agent (tidak diterjemahkan) | jarang; ikuti aturan di file itu |

## Data penting (struct)
`ts_Enemy`: satu musuh.

| Field | Tipe | Artinya |
|-------|------|---------|
| `pos` | `Vec2` | posisi pusat musuh (piksel) |
| `dir` | `Vec2` | dasher: arah terjang yang dikunci saat windup mulai |
| `speed` | `float` | kecepatan jalan (px per detik *waktu dunia*), sudah dikali kurva wave |
| `timer` | `float` | dasher: sisa waktu dunia di fasenya; shooter: waktu dunia sampai tembakan berikutnya |
| `hurt` | `float` | detik waktu asli kedipan "baru kena" (kosmetik, untuk Brute) |
| `kind` | `int` | `ts_Kind`: `TS_CHASER`, `TS_DASHER`, `TS_SHOOTER`, `TS_BRUTE` |
| `phase` | `int` | `ts_Phase` (khusus dasher): `WALK`, `WINDUP`, `DASH`, `RECOVER` |
| `hp` | `int` | sisa nyawa (1, Brute 3) |
| `alive` | `bool` | `false` berarti slot kosong dan boleh dipakai musuh baru |

`ts_Bullet`: satu peluru (pemain dan musuh berbagi satu pool).

| Field | Tipe | Artinya |
|-------|------|---------|
| `pos`, `vel` | `Vec2` | posisi dan kecepatan (px per detik waktu dunia) |
| `hits_left` | `int` | peluru pemain: berapa musuh lagi yang bisa ditembus (1 biasa, 3 Pierce) |
| `last_hit` | `int` | indeks musuh terakhir yang kena, supaya satu peluru tidak memukul Brute berkali-kali |
| `from_enemy` | `bool` | peluru musuh (merah) atau peluru pemain (kuning) |
| `pierce` | `bool` | hanya untuk gambar |
| `alive` | `bool` | `false` berarti slot kosong |

`ts_Pickup`: `pos`, `life` (sisa detik waktu dunia), `kind` (`ts_PickupKind`), `alive`. `ts_Wave`: `counts[TS_KIND_COUNT]` (jumlah per jenis) dan `gap` (jeda spawn).

`time_shooter_State`: seluruh keadaan game.

| Field | Tipe | Artinya |
|-------|------|---------|
| `player` | `Vec2` | posisi pemain |
| `time_scale` | `float` | 0 = Stasis, `TS_IDLE_SCALE` (0,04) = beku, 1 = normal; naik-turun halus. Dibaca front-end untuk gauge, tint, ekor peluru, dan backdrop |
| `enemies[TS_MAX_ENEMIES]` | `ts_Enemy` | pool musuh (maks. 40) |
| `bullets[TS_MAX_BULLETS]` | `ts_Bullet` | pool peluru (maks. 64) |
| `pickups[TS_MAX_PICKUPS]` | `ts_Pickup` | pool pickup (maks. 4) |
| `spawn_timer` | `float` | hitung mundur spawn berikutnya |
| `cooldown`, `burst` | `float` | waktu asli: jeda tembak dan sisa "dunia berjalan karena baru menembak" |
| `world_time` | `float` | total detik waktu dunia yang sudah berjalan (untuk skor) |
| `ammo`, `ammo_timer` | `int`, `float` | amunisi 0..6 dan waktu dunia menuju isi berikutnya |
| `stasis_charges`, `stasis_left` | `int`, `float` | charge Stasis (0..3) dan sisa detik Stasis aktif (waktu asli) |
| `shield`, `invuln`, `pierce_shots` | `bool`, `float`, `int` | perisai, sisa kebal (waktu asli), peluru tembus tersisa |
| `wave`, `wave_state`, `wave_timer` | `int`, `int`, `float` | nomor wave, `ts_WaveState` (`BANNER`/`FIGHT`/`INTERMISSION`), sisa waktu asli banner/jeda |
| `queue[TS_KIND_COUNT]` | `int` | musuh wave ini yang belum di-spawn |
| `pickup_rot` | `int` | pickup pasti berikutnya (bergantian) |
| `points`, `chain`, `combo_timer`, `kills` | `int`/`float` | poin, panjang rantai combo, sisa jendela combo (waktu dunia), jumlah kill |
| penghitung kejadian | `int` | `hit_events`, `cancel_events`, `brute_hit_events`, `shot_events`, `dry_events`, `stasis_events`, `pickup_events`, `wave_events`, `clear_events`, dan posisi/nilai terakhir (`last_kill`, `last_kill_kind`, `last_kill_points`, `last_hit`, `last_cancel`, `last_brute_hit`, `last_pickup_kind`, `last_clear_bonus`) untuk front-end |
| `over` | `bool` | `true` setelah pemain mati |
| `rng` | `Rng` | pengacak deterministik, di-seed dari `ctx->seed` |

## Fungsi-fungsi penting
| Fungsi | Tugas | Dipanggil dari |
|--------|-------|----------------|
| `time_shooter_init(s, seed)` | Mengosongkan semua pool, menaruh pemain di tengah, mengisi nilai awal, memulai banner wave 1 | `play_game()` |
| `time_shooter_step(s, in, dt)` | Satu langkah logic (lihat "Cara kerja per frame") | `play_game()` tiap frame, dan unit test |
| `time_shooter_is_over(s)`, `time_shooter_score(s)` | Status akhir dan `points + (int)world_time` | `play_game()`, HUD |
| `time_shooter_ease_scale(cur, target, dt)` | Satu langkah easing `time_scale` (naik cepat, turun lambat, mendarat tepat di target) | `update_time_scale`, test |
| `time_shooter_enemy_radius(kind)`, `time_shooter_enemy_hp(kind)` | Ukuran dan nyawa per jenis (front-end memakainya juga, jadi gambar dan hitbox selalu sama) | logic, front-end |
| `time_shooter_wave_def(wave)`, `time_shooter_wave_speed(wave)`, `time_shooter_shot_interval(wave)` | Baris tabel wave (diskalakan di luar tabel), pengali kecepatan musuh, jeda tembak shooter | logic, test |
| `time_shooter_multiplier(s)`, `time_shooter_enemies_left(s)` | Pengali combo untuk kill berikutnya; musuh hidup + antrean | logic, HUD |
| `spawn_enemy`, `edge_spawn_point` (static) | Mengisi slot musuh dengan nilai per jenis, mencari titik di tepi layar (> 280 px dari pemain, 6 percobaan) | `update_spawns` |
| `update_dasher`, `update_shooter`, `update_enemy` (static) | Perilaku per jenis | `time_shooter_step` |
| `separate_enemies` (static) | Musuh bertumpuk saling dorong (O(n^2), n <= 40), dalam waktu dunia | `time_shooter_step` |
| `update_bullets`, `bullet_vs_enemies`, `bullet_vs_enemy_bullets` (static) | Gerak peluru dan tabrakan (menembus, membatalkan peluru musuh) | `time_shooter_step` |
| `award_kill`, `damage_enemy`, `shockwave`, `player_hit` (static) | Poin + combo + drop, kurangi nyawa musuh, ledakan Shield, kontak mematikan | peluru, kontak |
| `update_spawns`, `begin_fight`, `check_wave_cleared`, `update_wave_clock` (static) | Mesin wave | `time_shooter_step` |
| `draw_*`, `react`, `fill_poly` (di `_game.c`) | Menggambar dan efek (`fill_poly` menggantikan `DrawPoly` untuk isi bangun datar, karena renderer software CI tidak mengisinya) | `play_game()` |

## Angka yang bisa diutak-atik
| Konstanta | Nilai sekarang | File | Efek kalau diubah |
|-----------|----------------|------|-------------------|
| `TS_IDLE_SCALE` | `0.04` | `.h` | makin besar, dunia makin bergerak saat kamu diam |
| `TAU_UP` / `TAU_DOWN` | `0.05` / `0.12` detik | `.c` | kecepatan easing waktu naik / turun |
| `TS_MAX_ENEMIES` / `TS_MAX_BULLETS` / `TS_MAX_PICKUPS` | `40` / `64` / `4` | `.h` | batas pool; penuh berarti spawn atau tembakan dilewati |
| `TS_ALIVE_CAP` | `24` | `.h` | musuh hidup maksimal per wave |
| `TS_AMMO_MAX`, `AMMO_REGEN` | `6`, `0.5` detik waktu dunia | `.h`, `.c` | ukuran magasin dan kecepatan isi ulang |
| `TS_STASIS_MAX`, `TS_STASIS_TIME`, `START_STASIS` | `3`, `2.5` detik, `1` | `.h`, `.c` | berapa banyak dan berapa lama Stasis |
| `TS_PIERCE_MAX` | `12` (+6 per pickup, tembus 3) | `.h`, `.c` | batas peluru tembus |
| `TS_INVULN_TIME`, `TS_SHOCK_R` | `1.0` detik, `130` px | `.h` | kebal dan jangkauan shockwave Shield |
| `TS_COMBO_WINDOW`, `TS_COMBO_MAX_MULT` | `1.8` detik waktu dunia, `5` | `.h` | jendela rantai dan batas pengali |
| `TS_PICKUP_LIFE`, `KILL_DROP_CHANCE` | `12` detik waktu dunia, `0.06` | `.h`, `.c` | umur pickup dan peluang drop dari kill |
| `TS_BANNER_TIME`, `TS_INTERMISSION_TIME` | `1.2`, `3.0` detik waktu asli | `.h` | lama banner dan jeda |
| `PLAYER_SPEED` | `260` px/detik | `.c` | kecepatan pemain |
| `TS_PLAYER_R`, `TS_BULLET_R`, `ENEMY_BULLET_R` | `14`, `6`, `6` | `.h`, `.c` | radius tabrakan |
| `BULLET_SPEED`, `ENEMY_BULLET_SPEED` | `720`, `240` px/detik | `.c` | kecepatan peluru |
| `FIRE_COOLDOWN`, `FIRE_BURST` | `0.25`, `0.20` detik | `.c` | jeda tembak dan lama waktu berjalan setelah menembak |
| `TS_TOP_MARGIN` | `44` px | `.h` | batas atas area bermain |
| `CHASER_*`, `DASHER_*`, `SHOOTER_*`, `BRUTE_*` | lihat tabel musuh | `.c` | perilaku tiap jenis; `TS_DASH_LENGTH` (224) harus = lama dash x kecepatan dash |
| `WAVES[]` | tabel 6 baris | `.c` | isi dan ritme wave; di luar tabel +18% jumlah per wave |
| `time_shooter_wave_speed` | `+4%` per wave | `.c` | kurva kesulitan kecepatan |
| `SPAWN_REAL_RATE` | `0.25` | `.c` | porsi waktu asli minimal untuk jam spawn (anti-camping) |
| `SEPARATION_RATE` | `10` | `.c` | seberapa cepat musuh bertumpuk saling dorong |
| `WAVE_BONUS`, `CANCEL_POINTS`, `NORMAL_POINTS`, `BRUTE_POINTS` | `250` x wave, `10`, `100`, `250` | `.c` | nilai poin |

### Keseimbangan (hasil bot, 100 seed per tingkat)
Angka ini dari bot buatan di luar repo (bukan manusia, jadi hanya perkiraan kasar): bot **pemula** (reaksi 0,33 detik, tanpa Stasis/pickup) rata-rata mati di wave 6 (sekitar 110 detik); bot **bagus** (reaksi 0,13 detik, memakai Stasis dan pickup) rata-rata di wave 13 (sekitar 5 menit); bot **ahli** (reaksi 0,03 detik) wave 14. Penyebab kematian terbanyak adalah peluru Shooter. Bot "camper" yang tidak pernah bergerak: sebelum aturan anti-camping hidup 10 menit lebih; sesudahnya mati di wave 5-6 (5-7 menit), dengan skor jauh lebih kecil per menit daripada bermain aktif.

## Cara menjalankan dan menguji
```bash
# test logic saja (tanpa raylib, ~1 detik)
cmake --preset logic && cmake --build --preset logic && ctest --preset logic -R "^time_shooter\."

# main game-nya
cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade

# smoke run headless: jalankan game 300 frame dan simpan screenshot PNG
cmake --preset headless && cmake --build --preset headless && build/headless/bin/arCade --smoke time_shooter --frames 300 --out smoke-out
```

| Test | Menjaga aturan apa |
|------|--------------------|
| `test_ease_scale_goes_up_fast_and_down_slow` | easing mendarat tepat di 1,0 dan `TS_IDLE_SCALE`; naik lebih cepat daripada turun |
| `test_scale_has_real_values_between_the_limits` | satu ketukan gerak menghasilkan nilai di antara batas, dan melepas tombol menurunkannya bertahap |
| `test_scale_never_leaves_its_range` | `time_scale` selalu di 0..1 (input monkey) |
| `test_world_is_frozen_when_idle` | diam 2 detik: musuh hampir tidak bergerak (< 12 px), `time_scale` tepat `TS_IDLE_SCALE` |
| `test_world_runs_when_moving` | bergerak 1 detik: musuh menempuh > 60 px dan `time_scale == 1` |
| `test_chaser_walks_straight_at_the_player` | chaser lurus ke pemain dengan kecepatan x waktu dunia |
| `test_stasis_freezes_the_world_even_while_walking` | Stasis: tidak satu piksel pun musuh bergerak walau pemain berjalan; memakai 1 charge |
| `test_stasis_ends_after_its_duration` | Stasis habis setelah 2,5 detik dan waktu berjalan lagi |
| `test_stasis_needs_a_charge_and_a_fight` | tanpa charge atau saat banner tidak ada Stasis; tombol ditekan lagi saat aktif diabaikan |
| `test_bullets_fired_in_stasis_hang_until_it_ends` | peluru yang ditembak saat Stasis menggantung sampai Stasis selesai |
| `test_ammo_costs_one_per_shot_and_empty_means_dry` | 6 tembakan lalu klik kosong (`dry_events`) |
| `test_ammo_regenerates_only_in_world_time` | diam 10 detik hampir tidak mengisi; berlari 2 detik mengisi; berhenti di maksimum |
| `test_cooldown_limits_fire_rate` | menahan tembak 0,1 detik hanya 1 peluru |
| `test_bullet_kills_enemy` | peluru mematikan musuh, `kills == 1`, skor >= 100 |
| `test_dasher_locks_its_line_dashes_straight_then_recovers` | windup mengunci arah (pemain menyingkir, garis tidak ikut), dash lurus sejauh `TS_DASH_LENGTH`, recover diam, lalu jalan lagi |
| `test_dasher_far_away_just_walks` | dasher jauh hanya berjalan pelan |
| `test_shooter_keeps_its_distance` | shooter jauh mendekat, shooter dekat mundur, sampai 250-350 px |
| `test_shooter_fires_an_aimed_bullet_on_its_timer` | menembak peluru 240 px/detik ke arah pemain; jeda makin pendek per wave dengan batas bawah 1,1 |
| `test_brute_takes_three_hits` | Brute butuh 3 peluru, berkedip, bernilai 250 |
| `test_each_kind_has_its_own_size_and_hp` | radius dan nyawa per jenis |
| `test_enemy_bullets_follow_world_time` | peluru musuh menggantung saat diam, melaju saat bergerak |
| `test_enemy_bullet_kills_the_player` | peluru musuh membunuh pemain |
| `test_player_bullet_cancels_an_enemy_bullet` | dua peluru saling hancur, +10 poin |
| `test_pierce_shot_passes_through_three_enemies` | peluru tembus mematikan 3 musuh berderet, yang ke-4 selamat |
| `test_normal_shot_stops_at_the_first_enemy` | peluru biasa berhenti di musuh pertama |
| `test_shield_absorbs_a_hit_with_a_shockwave_and_i_frames` | perisai menyerap, shockwave membunuh yang dekat, Brute -1 nyawa dan terdorong, kebal 1 detik, sesudahnya mematikan |
| `test_shield_also_eats_an_enemy_bullet` | perisai juga menyerap peluru musuh |
| `test_touching_an_enemy_ends_the_game` | sentuh musuh = game over, skor tidak berubah setelahnya |
| `test_walking_into_a_frozen_enemy_is_deadly` | berjalan ke musuh yang beku (Stasis) tetap mematikan |
| `test_pickups_are_collected_and_capped` | memungut tiga jenis, batas maksimum, yang jauh tidak terambil |
| `test_pickups_expire_in_world_time` | pickup hilang setelah 12 detik waktu dunia, bukan waktu asli |
| `test_kills_sometimes_drop_a_pickup` | kill sesekali menjatuhkan pickup, tidak lebih dari 4 slot |
| `test_combo_multiplier_grows_and_is_capped` | 100,100,100,200,...,500 dan berhenti di x5 |
| `test_combo_window_runs_in_world_time` | rantai bertahan saat dunia beku dan putus setelah ~1,8 detik waktu dunia |
| `test_score_adds_points_bonuses_and_world_seconds` | rumus skor |
| `test_wave_table_and_scaling` | W1 hanya chaser, W2 dasher, W3 shooter, W4 brute; di luar tabel lebih besar dan jeda lebih rapat; kecepatan +4% per wave |
| `test_wave_flow_banner_fight_clear_intermission_next` | BANNER -> FIGHT -> CLEARED (bonus + pickup) -> INTERMISSION -> wave berikutnya, waktu berjalan normal di banner dan jeda |
| `test_guaranteed_pickups_rotate_through_all_kinds` | pickup pasti bergantian Stasis, Shield, Pierce |
| `test_alive_cap_is_respected` | tidak pernah lebih dari 24 musuh hidup |
| `test_spawns_are_on_the_edges` | musuh muncul di tepi layar |
| `test_overlapping_enemies_slide_apart_in_world_time` | musuh bertumpuk saling dorong, tetapi tidak saat dunia beku |
| `test_spawn_clock_trickles_while_frozen_but_not_in_stasis` | jam spawn berjalan pelan saat diam, berhenti total saat Stasis |
| `test_a_camper_who_never_moves_eventually_dies` | pemain yang tidak pernah bergerak akhirnya mati (aturan anti-camping) |
| `test_deterministic_and_bounded_with_monkey` | 6000 langkah input acak, 4 seed: hasil sama untuk seed sama, state selalu terbatas dan tidak NaN, array tidak meluap, skor tidak turun |

## Jebakan dan hal yang perlu diingat
- **Semua yang bergerak selain pemain harus memakai `wdt`.** Contoh benar: `e->pos = vec2_add(e->pos, vec2_scale(dir, e->speed * wdt));`. Kalau kamu menulisnya dengan `dt`, musuh tetap bergerak saat pemain diam dan hook-nya hilang. Pengecualian yang disengaja: timer banner/jeda, `invuln`, `stasis_left`, `cooldown`, `burst`, dan kedipan `hurt` memakai waktu asli; jam spawn memakai `max(wdt, dt * 0.25)` (anti-camping) dan berhenti total saat Stasis.
- Array berukuran tetap (`TS_MAX_*`), tidak ada alokasi memori. Array penuh artinya spawn atau tembakan dilewati, bukan error.
- Front-end memicu efek dengan memantau **penghitung kejadian** (`kills`, `hit_events`, `pickup_events`, ...). Kalau kamu menambah jenis kejadian baru, tambahkan penghitungnya di logic dan satu cabang di `react()`.
- Peluru pemain diperiksa setelah musuh bergerak dan *sebelum* kontak dengan pemain, jadi tembakan yang membunuh musuh pada langkah yang sama dengan sentuhan menyelamatkan pemain.
- Tabrakan dengan pemain dicek tiap langkah walau `wdt = 0`. Itu disengaja: pemain bergerak dengan waktu asli, jadi di Stasis dia masih bisa menabrak musuh beku.
- Radius digambar dari `time_shooter_enemy_radius()` dan konstanta `TS_*`, tidak ditulis ulang di front-end, supaya gambar dan hitbox tidak berselisih.
- `DrawPoly` (isi bangun datar) tidak tergambar di renderer software yang dipakai smoke test CI, makanya `fill_poly()` di front-end menyusunnya dari segitiga. Garis tepinya (`DrawPolyLines`) aman.
- Menahan klik kiri membuat waktu berjalan sekitar 80% dari waktu selama masih ada amunisi. Klik kosong tidak memberi `burst`.
- Game ini `order = 10` (posisi pertama di menu).

## Langkah implementasi (Implementation steps)

### Prioritas dari diskusi tim
- [x] **Bikin lebih sulit**: dikerjakan dengan beberapa opsi sekaligus. Jenis musuh baru (Dasher, Shooter, Brute) dan peluru musuh, wave dengan tabel dan kurva (+4% kecepatan, +18% jumlah per wave), amunisi yang hanya terisi saat dunia berjalan (jadi berhenti punya harga), Stasis terbatas, dan jam spawn yang tidak pernah berhenti total (anti-camping). Hasil ukur bot dicantumkan di bagian "Keseimbangan". Opsi "musuh yang tidak sepenuhnya ikut membeku" tidak dipakai: Shooter dan Dasher sudah membuat berhenti berisiko lewat peluru menggantung dan garis terjang, tanpa merusak hook.
- [x] **Time bar di kiri bawah tidak berguna**: dipilih opsi (a). `time_scale` kini naik-turun halus (`time_shooter_ease_scale`), jadi bar menunjukkan nilai sungguhan, dan satu ketukan gerak menggerakkan dunia sedikit. Bar dipindah ke kiri atas (di bawah HUD) supaya tidak tertutup stick sentuh di HP; test lama `test_world_runs_when_moving` dan `test_world_is_frozen_when_idle` disesuaikan (waktu mendarat tepat di 1,0 dan `TS_IDLE_SCALE`).

### Langkah dari design awal
1. [x] Variasi musuh: field `kind` di `ts_Enemy` (Chaser, Dasher, Shooter, Brute) dan muncul sesuai tabel wave.
2. [x] Peluru musuh: `ts_Bullet.from_enemy`, ikut `wdt` (peluru menggantung saat dunia beku), bisa ditembak jatuh.
3. [x] Wave dan kurva kesulitan: tabel `WAVES` (array of struct) menggantikan timer spawn linear.
4. [x] Pickup: Stasis, Shield, Pierce (array of struct + tabrakan lingkaran). Token "slow-motion" menjadi Stasis.
5. [x] Juice: tint dan cincin jam saat Stasis, slow-motion saat mati, penghitung combo, popup skor, banner wave, partikel per jenis, suara sintetis.
6. [x] Test: satu test per aturan di `tests/test_time_shooter.c`.

## Pseudocode (untuk laporan)
```
PROSEDUR step(state, input, dt)
    JIKA game over MAKA KEMBALI
    gerakkan pemain (waktu asli); kurangi cooldown, burst, invuln, stasis_left dengan dt
    JIKA tombol aksi DAN ada charge DAN sedang FIGHT MAKA stasis_left <- 2.5; charge <- charge - 1
    JIKA tombol tembak DAN cooldown = 0 MAKA
        JIKA amunisi > 0 MAKA buat peluru ke arah mouse; amunisi <- amunisi - 1; burst <- 0.2
        cooldown <- 0.25
    kurangi timer banner atau jeda; kalau habis, mulai FIGHT atau wave berikutnya
    JIKA stasis_left > 0 MAKA time_scale <- 0
    JIKA TIDAK time_scale <- easing menuju (1 jika bergerak/burst/bukan FIGHT, jika tidak 0.04)
    world_dt <- dt * time_scale
    JIKA FIGHT MAKA kurangi timer spawn dengan max(world_dt, dt * 0.25) (0 saat stasis); spawn musuh dari antrean
    UNTUK SETIAP musuh: bergerak sesuai jenisnya dengan world_dt
    musuh yang bertumpuk saling dorong
    UNTUK SETIAP peluru: gerak dengan world_dt
    UNTUK SETIAP peluru pemain: kena musuh -> kurangi nyawa (mati: poin x pengali combo); kena peluru musuh -> keduanya hilang
    UNTUK SETIAP musuh atau peluru musuh yang menyentuh pemain
        JIKA kebal MAKA abaikan
        JIKA ada shield MAKA shield hilang; kebal 1 detik; shockwave 130 px
        JIKA TIDAK game over
    pickup: kurangi umur dengan world_dt; jika disentuh pemain, terapkan efeknya
    isi ulang amunisi dengan world_dt; kurangi timer combo dengan world_dt
    JIKA semua musuh wave sudah muncul DAN tidak ada yang hidup MAKA bonus wave; pickup pasti; mulai jeda
AKHIR PROSEDUR
```

## Flowchart (untuk laporan)
```mermaid
flowchart TD
    A([Mulai]) --> B["init: pemain di tengah, banner WAVE 1"]
    B --> C{"loop masih jalan?"}
    C -- tidak --> Z([Kembalikan skor])
    C -- ya --> D[baca input]
    D --> E["gerakkan pemain (waktu asli), Stasis, tembak"]
    E --> F{"Stasis aktif?"}
    F -- ya --> G["time_scale = 0"]
    F -- tidak --> H{"bergerak, baru menembak, atau bukan FIGHT?"}
    H -- ya --> I["time_scale naik cepat ke 1"]
    H -- tidak --> J["time_scale turun pelan ke 0.04"]
    G --> K["wdt = dt x time_scale"]
    I --> K
    J --> K
    K --> L["spawn, gerakkan musuh dan peluru dengan wdt"]
    L --> M{"peluru pemain kena musuh atau peluru musuh?"}
    M -- ya --> N["kurangi nyawa / hapus, poin x combo"]
    M -- tidak --> O{"pemain menyentuh musuh atau peluru musuh?"}
    N --> O
    O -- "ya, ada shield" --> P["shield hilang, kebal 1 detik, shockwave"]
    O -- "ya, tanpa shield" --> Z
    O -- tidak --> Q{"wave selesai?"}
    P --> Q
    Q -- ya --> R["bonus wave, pickup, jeda 3 detik, wave berikutnya"]
    Q -- tidak --> S[gambar frame]
    R --> S
    S --> C
```

## Konsep kuliah yang dipakai
| Konsep (Pertemuan) | Di mana (file : fungsi) |
|--------------------|-------------------------|
| Struct + array of struct (9, 13) | `time_shooter_logic.h` : `ts_Enemy enemies[]`, `ts_Bullet bullets[]`, `ts_Pickup pickups[]`, tabel `WAVES[]` di `.c` |
| Enum (13) + switch (5) | `ts_Kind`, `ts_Phase`, `ts_WaveState`; `update_enemy`, `update_dasher` (mesin 4 fase) |
| Perulangan (6) | `time_shooter_step` memutar semua musuh, peluru, pickup; `separate_enemies` (loop bersarang) |
| Percabangan (5) | aturan `time_scale`, tabrakan, shield, combo |
| Operator + fungsi matematika (4, 12) | `vec2_norm`, `vec2_dist`; easing dengan `expf` di `time_shooter_ease_scale` |
| Fungsi (11) | `spawn_enemy`, `fire_bullet`, `award_kill`, `shockwave`, fungsi helper publik `time_shooter_*` |
| Pointer ke struct (10) | `ts_Enemy *e`, `ts_Bullet *b` dipakai di hampir semua fungsi update |
| Array (9) | tabel `WAVES[TS_WAVE_ROWS]` dengan `counts[TS_KIND_COUNT]`, array `queue[]` |
