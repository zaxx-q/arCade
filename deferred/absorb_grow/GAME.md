# Absorb and Grow - design brief

**Owner:** Member 6 (juga editor laporan)  **Folder:** `deferred/absorb_grow/`  **Status:** selesai dirombak (dunia tanpa batas dengan zoom kamera, 6 jenis blob, 5 tahap, raksasa APEX, boss "Maw", dash, rantai/chain)

## Hook
Katamari di cawan petri, tapi **kamu tidak pernah jadi yang terbesar**. Telan apa pun yang jelas lebih kecil darimu, lari dari apa pun yang jelas lebih besar. Setiap kali kamu cukup besar untuk masuk tahap baru (Petri Dish, Pond, Reef, Deep Sea, Abyss), kamera zoom out, warna dunia berubah, dan **blob yang lebih besar darimu muncul dari tepi layar**. Di tahap terakhir muncul **the Maw**; menelannya adalah satu-satunya cara menang.

## Penjelasan sederhana
Kamu adalah satu blob di **dunia tanpa batas**. Aturan dasarnya sama seperti dulu: blob yang jauh lebih kecil bisa kamu telan, yang jauh lebih besar akan menelanmu, yang seukuran tidak berbahaya. Warna memberi tahu hubungannya: **hijau** = bisa dimakan, **merah** = bahaya, **kuning** = seukuranmu (aman), **oranye berduri** = menyakitkan kalau disentuh.

Yang baru:
- **Kamera zoom.** Makin besar kamu, makin jauh kamera mundur (`zoom = (AG_START_R / r)^0.75`). Di layar kamu hanya tampak sedikit lebih besar, tetapi dunia di sekitarmu mengecil, dan blob yang tadinya raksasa jadi makanan. Kecepatan yang kamu *lihat* hampir sama di semua ukuran.
- **Dunia dibuat di sekitarmu.** Tidak ada tepi. Blob yang tertinggal jauh di belakang dipakai ulang dan muncul lagi tepat di luar layar, sering di arah kamu bergerak. Ukuran blob baru **selalu relatif terhadap ukuranmu** (0,08x sampai 6x jari-jarimu), jadi selalu ada makanan dan selalu ada bahaya.
- **Jenis blob.** *Drifter* (melayang tenang), *Prey* (kabur darimu, tapi lebih lambat), *Hunter* (mengejar selama lebih besar darimu, tapi lebih lambat), *Spiky* (berduri: tidak bisa dimakan, sentuhannya mengurangi luasmu), *Apex* (raksasa yang muncul tiap masuk tahap baru), dan *Maw* (boss terakhir).
- **5 tahap.** Masuk tahap baru saat jari-jarimu mencapai 34, 85, 210, 520 (kira-kira 2,5x tahap sebelumnya). Tiap tahap punya banner, warna latar, dan campuran blob sendiri: makin dalam, makin banyak Hunter dan Spiky.
- **Dash** (Space): lompatan cepat (2,3x kecepatan, 0,3 detik) yang membakar 3% luasmu. Hanya bisa dipakai kalau kamu sudah sedikit lebih besar dari awal, dan ada cooldown 1,4 detik.
- **Chain.** Menelan lagi dalam 1,2 detik menaikkan pengali skor sampai x8.
- **Menang** = menelan the Maw. Kalah = ditelan, atau waktu 180 detik habis.

Di balik layar, semua keputusan "siapa menelan siapa" ada di **satu fungsi**, `absorb_grow_relation()`. Logic memakainya untuk aturan, front-end memakainya untuk warna, jadi warna di layar tidak bisa berbohong.

Aturan ada di `absorb_grow_logic.c` (tanpa raylib, bisa di-test di terminal). `absorb_grow_game.c` hanya membaca input, memanggil `absorb_grow_step()`, dan menggambar (kamera zoom, grid latar, blob berbentuk organik, mata, partikel, banner, suara).

**Kalau cuma punya 1 menit:** inti game ada di tiga tempat: `absorb_grow_relation` (aturan 1,1x), `swallow` (rumus luas `r = sqrt(r^2 + 0.7 * b.r^2)`), dan `check_stage` (tiap tahap baru memunculkan raksasa di tepi layar).

## Kontrol
- **PC:** WASD / panah untuk bergerak, **Space** untuk dash. Makin besar kamu, makin sedikit melambat (sangat sedikit).
- **HP (touch):** stick virtual untuk bergerak, tombol aksi untuk dash. Tidak ada kontrol lain, jadi tidak ada yang tumpang tindih dengan HUD di kiri atas.
- Esc: kembali ke menu (tidak mencatat skor kalau run belum selesai).

## Aturan dan skor
Aturan "jelas lebih kecil / lebih besar" memakai selisih 10% (faktor 1,1), dan **hanya ada di `absorb_grow_relation`**:

| Hubungan | Syarat | Akibat |
|----------|--------|--------|
| `AG_REL_EDIBLE` (hijau) | `r > blob.r * 1.1` dan bukan Spiky | bisa ditelan kalau pusat blob masuk `d < r - blob.r * 0.3` |
| `AG_REL_DANGER` (merah) | `blob.r > r * 1.1` (termasuk Spiky yang lebih besar) | menelanmu kalau `d < blob.r - r * 0.3`: game over |
| `AG_REL_HURTS` (oranye) | Spiky yang tidak lebih besar dari `1,1 r`, tapi `>= 25%` dari `r` | menyentuhnya mengurangi luas, tidak membunuh |
| `AG_REL_SIMILAR` (kuning) | selain itu (termasuk Spiky yang lebih kecil dari 25% `r`) | tidak terjadi apa-apa |

Pertumbuhan memakai **luas**, dan hanya 70% yang masuk: `r = sqrt(r^2 + 0.7 * b.r^2)`.

**Spike:** menyentuh Spiky mengurangi 15% luasmu (jari-jari tidak pernah di bawah `AG_START_R`), melemparmu keluar dari kontak, dan kamu kebal duri selama 1 detik. Jadi satu duri tidak bisa menghajarmu terus-menerus.

**Dash:** butuh `r > AG_DASH_MIN_R` (1,15 x jari-jari awal), butuh arah gerak yang sudah diketahui, membakar 3% luas, kecepatan x2,3 selama 0,3 detik ke arah yang dipegang saat dash (stick boleh dilepas), cooldown 1,4 detik.

**Skor** (`absorb_grow_score` = `points`, hanya bisa naik):
- Menelan blob: `(10 + 2 * blob.r)` dibulatkan ke bawah, dikali **chain** (1 sampai 8). Chain naik kalau kamu menelan lagi dalam 1,2 detik dari telanan sebelumnya; kalau lebih lama, chain mulai dari 1 lagi.
- Bonus naik tahap: `500 x nomor tahap` (500, 1000, 1500, 2000).
- Menang (menelan Maw): bonus `2000` + `20` per detik sisa waktu, ditambah poin menelan Maw itu sendiri.

Skor tetap terisi walaupun kalah, jadi tahap yang dicapai selalu terasa.

## Cara kerja per frame
1. `arcade_poll(&in)` mengisi `ArcadeInput` (`move_x`, `move_y`, `action_pressed`).
2. `absorb_grow_step(&s, &in, ARC_DT)`:
   1. Kalau `over` sudah `true`, langsung keluar.
   2. Kurangi `time_left`, `invuln`, `dash_left`, `dash_cd`; kurangi `chain_timer` dan reset `chain` kalau habis.
   3. `move_player`: arah input dinormalisasi (dan disimpan di `dir` kalau tidak nol); kalau sedang dash, arahnya `dir` dan kecepatannya x2,3; ditambah `knock` (dorongan setelah duri) yang cepat memudar. Dunia tanpa batas, jadi tidak ada penjepit tepi.
   4. `try_dash`: kalau `action_pressed`, cooldown selesai, cukup besar, dan ada arah: bakar 3% luas, `dash_left = 0.3`, `dash_cd = 1.4`, `dash_events++`.
   5. Untuk **setiap blob**: `update_blob` (perilaku menurut jenis: Prey kabur, Hunter mengejar, Apex/Maw mengejar atau kabur pelan, lainnya melayang) lalu `interact` (telan, ditelan, atau kena duri) lalu `keep_blob_in_range` (blob yang terlalu jauh atau terlalu kecil untuk terlihat dipakai ulang lewat `recycle_blob`; Apex dan Maw dipindahkan ke cincin luar layar, **tidak pernah dihapus**).
   6. `check_stage`: kalau `r` mencapai ambang tahap berikutnya, `stage++`, `stage_events++`, bonus poin, dan `spawn_special` memunculkan Apex (2,6x `r`) atau di tahap terakhir Maw (2,2x `r`) di cincin luar layar.
   7. Kalau `time_left <= 0`: `over = true`.
3. Front-end membandingkan setiap penghitung kejadian (`absorb_events`, `hurt_events`, `stage_events`, `dash_events`) dengan nilai terakhir yang ia lihat, lalu memicu efek di fungsi `react()`: partikel sebesar korban, popup skor, getaran layar, banner tahap, suara (nada naik tangga nada mengikuti chain). Zoom kamera dan warna latar bergerak halus menuju nilai dari logic. Lalu menggambar: latar (warna tahap + grid dua skala yang saling memudar + titik-titik parallax), blob yang lebih kecil darimu, jejak dan dirimu, blob yang lebih besar (di atasmu, supaya ancaman tidak pernah tertutup), panah di tepi layar untuk raksasa yang belum terlihat, lalu HUD.
4. Kalau `absorb_grow_is_over()` bernilai `true`, front-end memberi ekor slow-motion 90 frame dengan overlay ("THE MAW IS YOURS!", "SWALLOWED", atau "TIME'S UP"), lalu loop berhenti.

## Peta file
| File | Isinya | Edit di sini kalau ... |
|------|--------|------------------------|
| `absorb_grow_logic.h` | Konstanta `AG_*`, enum `ag_Kind` dan `ag_Relation`, struct `ag_Blob` dan `absorb_grow_State`, fungsi publik | menambah field state, jenis blob, atau konstanta yang dipakai front-end |
| `absorb_grow_logic.c` | Angka keseimbangan, tabel tahap dan bobot spawn, `absorb_grow_relation`, pembuatan blob, perilaku per jenis, menelan, duri, dash, tahap, `absorb_grow_step` | mengubah aturan atau keseimbangan |
| `absorb_grow_game.c` | Loop raylib, kamera dan zoom, latar, menggambar blob/pemain/HUD, `react()`, suara, `game_absorb_grow_def` | mengubah tampilan, efek, atau teks di menu |
| `tests/test_absorb_grow.c` | 31 unit test (hanya logic) | menambah atau mengubah aturan |
| `CMakeLists.txt` | Mendaftarkan game ke build | menambah file `.c` atau test baru |
| `GAME.md` | Dokumen ini | aturan atau kode berubah |
| `AGENTS.md` | Instruksi untuk AI agent (tidak diterjemahkan) | jarang; ikuti aturan di file itu |

## Data penting (struct)
`ag_Blob`: satu blob selain pemain.

| Field | Tipe | Artinya |
|-------|------|---------|
| `pos` | `Vec2` | posisi pusat di dunia (tanpa batas) |
| `vel` | `Vec2` | kecepatan sekarang; berbelok pelan menuju kecepatan yang diinginkan (`steer`) |
| `drift` | `Vec2` | kecepatan melayang pelan yang dituju kalau tidak ada yang menakuti atau menarik blob |
| `r` | `float` | jari-jari dalam satuan dunia |
| `agility` | `float` | porsi dari kecepatanmu yang dipakai saat kabur atau mengejar (0 = tidak pernah beraksi) |
| `phase` | `float` | hanya untuk front-end: offset goyangan supaya blob tidak berdenyut serempak |
| `kind` | `int` | `ag_Kind`: `AG_DRIFTER`, `AG_PREY`, `AG_HUNTER`, `AG_SPIKY`, `AG_APEX`, `AG_MAW` |

`absorb_grow_State`: seluruh keadaan game.

| Field | Tipe | Artinya |
|-------|------|---------|
| `pos` | `Vec2` | posisi pemain di dunia; kamera selalu mengikutinya |
| `r` | `float` | jari-jari pemain (awal `AG_START_R`; hanya duri dan dash yang bisa menguranginya, tidak pernah di bawah `AG_START_R`) |
| `dir` | `Vec2` | arah gerak terakhir yang tidak nol (arah dash kalau kamu diam) |
| `knock` | `Vec2` | dorongan setelah duri, memudar sendiri |
| `blobs[AG_MAX_BLOBS]` | `ag_Blob` | semua blob lain (selalu 120 slot terisi; yang ditelan atau tertinggal dipakai ulang) |
| `stage` | `int` | 0 sampai `AG_STAGES - 1`; tidak pernah turun |
| `time_left` | `float` | sisa waktu dalam detik |
| `absorbed` | `int` | jumlah blob yang sudah ditelan |
| `points` | `int` | skor (hanya naik) |
| `chain`, `chain_timer` | `int`, `float` | telanan beruntun dan sisa waktu jendela chain |
| `invuln` | `float` | sisa detik kebal duri |
| `dash_left`, `dash_cd` | `float` | sisa detik dash, dan sisa cooldown |
| `over`, `won` | `bool` | status akhir; `won` hanya `true` kalau Maw tertelan |
| `last_absorb`, `last_absorb_r`, `last_absorb_kind`, `absorb_events` | `Vec2`, `float`, `int`, `int` | telanan terakhir dan penghitungnya; front-end membandingkannya untuk memicu efek |
| `last_hurt`, `hurt_events` | `Vec2`, `int` | kena duri terakhir dan penghitungnya |
| `stage_events`, `dash_events` | `int` | penghitung naik tahap dan dash |
| `rng` | `Rng` | pengacak deterministik, di-seed dari `ctx->seed` |

## Fungsi-fungsi penting
| Fungsi | Tugas | Dipanggil dari |
|--------|-------|----------------|
| `absorb_grow_init(s, seed)` | Mengisi 120 blob di sekitar pemain (tidak ada yang menumpuk di atasnya) dan mengatur semua state awal | `play_game()`, test |
| `absorb_grow_step(s, in, dt)` | Satu langkah logic (lihat "Cara kerja per frame") | `play_game()` tiap frame, test |
| `absorb_grow_is_over(s)`, `absorb_grow_score(s)` | Status akhir dan skor | `play_game()`, hasil akhir |
| `absorb_grow_zoom(r)` | `(AG_START_R / r)^0.75`: 1,0 di awal, makin kecil makin besar kamu | front-end, logic |
| `absorb_grow_view_radius(r)` | Setengah diagonal layar dalam satuan dunia (734 / zoom): blob dibuat tepat di luar jarak ini | logic, front-end, test |
| `absorb_grow_speed(r)` | Kecepatanmu dalam satuan dunia: `210 * pelambat / zoom`, jadi kecepatan di layar hampir sama di semua ukuran | logic |
| `absorb_grow_stage_radius`, `_stage_name`, `_stage_of` | Tabel tahap (ambang 34, 85, 210, 520) dan nama tahap | logic, front-end |
| `absorb_grow_swallow_points(r, chain)` | `(10 + 2 r) x chain` | `swallow`, front-end, test |
| `absorb_grow_relation(player_r, b)` | **Satu-satunya tempat aturan 1,1x** (empat hasil di atas) | logic, front-end (warna), bot |
| `absorb_grow_find(s, kind)` | Mencari blob pertama dari jenis itu (pencarian linear), atau `NULL` | front-end (bar SIZE), test |
| `roll_blob`, `fill_blob` (static) | Memilih kelas blob dari tabel bobot tahap (`WEIGHTS`), ukuran relatif terhadap `r` pemain, kecepatan melayang, `agility` | `init`, `recycle_blob` |
| `ring_position` (static) | Titik di cincin tepat di luar layar; setengahnya condong ke arah gerakmu | `recycle_blob`, `spawn_special` |
| `recycle_blob` (static) | Mengubah satu slot menjadi blob baru biasa di cincin luar layar | `swallow`, `keep_blob_in_range` |
| `spawn_special` (static) | Menaruh Apex atau Maw menggantikan blob biasa yang paling jauh (pencarian nilai maksimum) | `check_stage` |
| `update_blob` (static) | Perilaku per jenis dengan `switch` | `absorb_grow_step` |
| `swallow`, `hurt_by_spike`, `interact` (static) | Apa yang terjadi antara pemain dan satu blob | `absorb_grow_step` |
| `try_dash`, `move_player`, `check_stage` (static) | Dash, gerak pemain, naik tahap | `absorb_grow_step` |

## Angka yang bisa diutak-atik
Semua angka di bawah adalah `#define` di bagian atas `absorb_grow_logic.c`, kecuali yang disebut berasal dari `absorb_grow_logic.h`.

| Konstanta | Nilai sekarang | Efek kalau diubah |
|-----------|----------------|-------------------|
| `AG_MAX_BLOBS` (`.h`) | `120` | jumlah slot blob; sekitar 25 yang terlihat di layar sekaligus |
| `AG_START_R` (`.h`) | `14` | jari-jari awal, dan batas bawah (duri dan dash tidak pernah menguranginya di bawah ini) |
| `AG_TIME` (`.h`) | `180` detik | batas waktu |
| `AG_STAGES` (`.h`) | `5` | jumlah tahap |
| `AG_CHAIN_MAX`, `AG_CHAIN_WINDOW` (`.h`) | `8`, `1,2` detik | batas dan jendela chain |
| `AG_DASH_MIN_R`, `AG_DASH_COOLDOWN` (`.h`) | `1,15 x AG_START_R`, `1,4` detik | seberapa besar kamu harus sebelum bisa dash, dan jeda antar-dash |
| `SCREEN_SPEED` | `210` px/detik | kecepatanmu di layar saat awal; **tuas paling langsung untuk lama game** (waktu menang berbanding lurus) |
| `ZOOM_POWER` | `0,75` | seberapa cepat kamera mundur |
| `HALF_DIAGONAL` | `734` | setengah diagonal layar 1280x720; menentukan jarak blob dibuat dan dipakai ulang |
| `SIZE_MARGIN` | `1,1` | selisih ukuran untuk "jelas lebih besar/kecil" (dipakai hanya di `absorb_grow_relation`) |
| `OVERLAP` | `0,3` | seberapa dalam pusat blob harus masuk sebelum tertelan |
| `EFFICIENCY` | `0,7` | porsi luas korban yang masuk ke luasmu |
| `SPIKE_MIN_REL`, `SPIKE_AREA_LOSS`, `SPIKE_INVULN` | `0,25`, `0,15`, `1,0` detik | ambang duri yang terlalu kecil untuk melukai, kehilangan luas, dan kebal sesudahnya |
| `DASH_COST`, `DASH_MULT`, `DASH_TIME` | `0,03`, `2,3`, `0,3` detik | biaya luas, pengali kecepatan, dan lama dash |
| `APEX_FACTOR`, `MAW_FACTOR` | `2,6`, `2,2` x `r` saat muncul | seberapa raksasa Apex dan Maw ketika muncul |
| `STAGE_R` (tabel) | `0, 34, 85, 210, 520` | ambang naik tahap; kira-kira 2,5x tiap tahap |
| `STAGE_BONUS`, `WIN_BONUS`, `WIN_TIME_BONUS` | `500` x tahap, `2000`, `20` per detik | skor |
| `FEAR_VIEWS`, `HUNT_VIEWS`, `BIG_HUNT_VIEWS` | `0,40`, `0,50`, `1,5` | jarak (dalam jari-jari pandang) tempat Prey takut, Hunter mengejar, dan Apex/Maw mengejar |
| `HUNTER_BASE`, `HUNTER_PER_STAGE` | `0,3`, `0,15` | porsi predator yang aktif mengejar: 30% di tahap 1, 90% di tahap 5 |
| `DESPAWN_VIEWS`, `MIN_PIXELS` | `1,6`, `0,7` px | blob lebih jauh dari ini, atau lebih kecil dari ini di layar, dipakai ulang |
| `STEER_RATE` | `4` per detik | seberapa cepat blob berbelok ke kecepatan yang diinginkan |
| `CRUMB_*`, `FOOD_*`, `SIMILAR_*`, `PREDATOR_*`, `SPIKY_*`, `GIANT_*` | `0,08-0,35`, `0,4-0,85`, `0,9-1,1`, `1,25-2,4`, `0,5-1,3`, `3-6` x `r` pemain | rentang ukuran tiap kelas blob |
| `WEIGHTS` (tabel `[tahap][kelas]`) | tahap 1: `38/34/8/6/1/1`, tahap 5: `18/22/8/25/17/4` (remah/makanan/seukuran/predator/duri/raksasa) | campuran blob tiap tahap: makin dalam makin banyak predator dan duri |
| agility Prey, Hunter, Apex, Maw (di `fill_blob`) | `0,45-0,75`, `0,65-0,85`, `0,5`, `0,55` x kecepatanmu | semuanya **lebih lambat darimu**, jadi lari lurus selalu berhasil dan mengejar Prey selalu mungkin |

### Keseimbangan (hasil bot, 200 seed per tingkat)
Angka ini dari bot buatan di luar repo (bukan manusia, jadi hanya perkiraan kasar). Bot hanya melihat isi layar, memilih keputusan tiap beberapa frame, memburu blob hijau terbaik (nilai / jarak), kabur dari merah dan oranye, dan memakai dash.

| Bot | Menang | Mati | Habis waktu | Waktu menang rata-rata |
|-----|--------|------|-------------|------------------------|
| bagus (reaksi 0,13 detik, selisih arah kecil, dash) | 61% | 39% | 0% | 63 detik |
| sedang (reaksi 0,23 detik, pandangan lebih sempit, lebih ceroboh) | 34% | 66% | 0% | 69 detik |
| pemula (reaksi 0,33 detik, tanpa dash, ceroboh) | 20% | 80% | 0% | 79 detik |

Bot bagus masuk tahap 2 sampai 5 rata-rata di detik 8, 20, 32, 44. Dari 200 run, 12 mati di tahap 1, 3 di tahap 2, 17 di tahap 3, 14 di tahap 4, dan 32 di tahap 5 (kesulitan naik ke arah akhir, seperti yang diinginkan). Perhatikan bahwa bot pemula (ceroboh dan tanpa dash) mati di tahap 1 pada 61 dari 200 run; manusia seharusnya lebih baik dari bot itu, tetapi kalau pemain baru sering mati di 20 detik pertama, kurangi `HUNTER_BASE` atau bobot predator tahap 1 di `WEIGHTS`. Batas 180 detik **tidak pernah tercapai oleh bot**; manusia yang lebih lambat dan ragu-ragu (mungkin 100 sampai 150 detik) yang akan merasakannya. Angka ini baru perkiraan, tolong main sendiri dan laporkan.

Temuan penting dari pengukuran: hampir semua pertumbuhan datang dari makanan berukuran **0,7 sampai 0,9** kali jari-jarimu (termasuk Hunter yang baru kamu lampaui), bukan dari remah kecil. Karena dunia selalu relatif terhadapmu, mengecilkan makanan atau mengurangi kepadatan blob hampir tidak mengubah lama game; yang mengubahnya adalah **kecepatan** (waktu menang berbanding lurus dengan `SCREEN_SPEED`) dan bahaya (jumlah Hunter dan Spiky per tahap).

## Cara menjalankan dan menguji
```bash
# test logic saja (tanpa raylib, ~1 detik)
cmake --preset logic && cmake --build --preset logic && ctest --preset logic -R "^absorb_grow\."

# main game-nya
cmake --preset dev && cmake --build --preset dev && build/dev/bin/arCade

# smoke run headless: jalankan game 300 frame dan simpan screenshot PNG
cmake --preset headless && cmake --build --preset headless && build/headless/bin/arCade --smoke absorb_grow --frames 300 --out smoke-out
```

| Test | Menjaga aturan apa |
|------|--------------------|
| `test_zoom_speed_and_view_helpers` | Zoom 1,0 di awal dan turun terus; kecepatan di layar hampir tetap; ukuran di layar tumbuh pelan (sekitar 25 px di r = 150) |
| `test_helpers_stay_finite_at_huge_sizes` | Tidak ada NaN atau tak hingga di r = 3000 |
| `test_stage_table` | Ambang tahap 34/85/210/520, kira-kira 2,5x tiap tahap |
| `test_init_is_sane_and_sized_relative_to_the_player` | Blob awal berukuran relatif terhadap pemain, tidak ada yang di atas pemain, cukup banyak remah, belum ada raksasa |
| `test_far_blobs_are_recycled_into_a_ring_outside_the_view` | Blob yang tertinggal jauh muncul lagi di cincin tepat di luar layar |
| `test_new_blobs_are_sized_by_the_current_player_size` | Blob baru mengikuti ukuranmu saat itu (dunia ikut tumbuh) |
| `test_deeper_stages_make_more_hunters_and_spikes` | Hunter dan Spiky makin banyak tiap tahap, dan sudah ada sejak tahap 1 |
| `test_blobs_too_small_to_see_are_recycled` | Blob yang terlalu kecil untuk terlihat dipakai ulang |
| `test_the_population_stays_full_and_finite` | Setelah 4000 langkah acak, semua 120 slot berisi blob yang sah |
| `test_relation_is_the_single_source_of_truth` | Empat hasil `absorb_grow_relation`, termasuk tepat 1,1x yang bukan "jelas lebih besar" |
| `test_swallowing_a_small_blob_adds_area_and_points` | Rumus luas 0,7, `absorbed`, `absorb_events`, poin `(10 + 2 r) x chain`, blob muncul lagi dari luar layar |
| `test_a_predator_ends_the_game_and_similar_size_is_harmless` | Blob jauh lebih besar = game over; blob seukuran tidak membahayakan |
| `test_a_blob_must_be_deep_inside_before_it_is_swallowed` | Menyentuh tepi tidak cukup: pusat blob harus masuk |
| `test_chain_multiplies_points_inside_its_window` | Chain naik dalam 1,2 detik, mengalikan poin, dan reset setelah jeda |
| `test_chain_is_capped` | Chain maksimal `AG_CHAIN_MAX` |
| `test_prey_flees_inside_its_fear_radius_only` | Prey kabur hanya saat kamu dekat |
| `test_prey_is_slower_than_you_so_a_chase_can_succeed` | Prey tercepat pun tertangkap dalam kejar lurus, tapi tidak seketika |
| `test_hunter_chases_only_while_bigger_and_inside_its_radius` | Hunter mengejar hanya selama lebih besar darimu dan dalam jangkauannya |
| `test_you_can_outrun_a_hunter` | Lari lurus dari Hunter tercepat selalu menambah jarak |
| `test_spiky_hurts_once_per_window_and_never_below_the_start_size` | Duri: -15% luas, sekali per jendela kebal, terlempar keluar kontak, tidak pernah di bawah `AG_START_R`, tidak bisa dimakan |
| `test_spiky_that_is_too_small_is_harmless_and_one_that_is_bigger_is_a_predator` | Duri kecil tidak melukai; duri yang lebih besar darimu membunuh seperti predator |
| `test_dash_costs_area_has_a_cooldown_and_a_minimum_size` | Biaya 3%, cooldown, ukuran minimum tepat di batas |
| `test_dash_is_faster_and_keeps_its_heading` | Dash lebih cepat dan terus ke arahnya walau stick dilepas |
| `test_each_stage_brings_one_apex_and_the_last_brings_the_maw` | Satu Apex per tahap (tahap 2 sampai 4), Maw di tahap 5, muncul di luar layar, dengan bonus poin tahap |
| `test_stages_never_go_backwards` | Tahap tidak turun walau kamu mengecil |
| `test_an_apex_hunts_you_and_runs_from_you_once_you_outgrow_it` | Apex mengejar selama lebih besar, kabur pelan setelah kamu melampauinya |
| `test_the_maw_is_swallowed_to_win_and_it_never_disappears` | Menelan Maw = menang dengan bonus; Maw yang tertinggal dipindah ke cincin, tidak dihapus; Maw yang lebih besar membunuh |
| `test_time_runs_out` | Setelah `AG_TIME`: game over, `won` false, `time_left` 0 |
| `test_no_nan_at_a_huge_size` | 3000 langkah acak di r = 3000: semuanya tetap berhingga |
| `test_monkey_only_loses_size_to_spikes_and_dashes_and_the_score_never_drops` | Input acak: ukuran hanya turun karena duri dan dash, tidak pernah di bawah `AG_START_R`, skor dan tahap tidak turun |
| `test_deterministic` | Seed dan input yang sama menghasilkan hasil yang sama |

## Jebakan dan hal yang perlu diingat
- **Aturan 1,1x hanya di `absorb_grow_relation`.** Logic dan warna di front-end sama-sama memanggilnya. Jangan menulis `r > b.r * 1.1` di tempat lain.
- **Aturan "jari-jari tidak pernah berkurang" sudah diganti.** Sekarang hanya duri dan dash yang bisa mengurangi `r`, dan tidak pernah di bawah `AG_START_R` (ada test). Mengubah ini butuh update dokumen ini.
- **Ukuran blob relatif terhadapmu saat dibuat**, tetapi blob yang sudah ada tetap pada ukurannya. Karena itu blob yang tadinya "seukuran" atau "predator" jadi makanan setelah kamu tumbuh. Inilah yang membuat pertumbuhan terasa eksponensial dan yang membuat Hunter yang baru kamu lampaui jadi sumber pertumbuhan utama.
- Semua gerak memakai `dt`, dan kecepatan pemain dibagi `zoom` supaya kecepatan di layar tetap. Jangan memakai `ARC_SCREEN_W/H` sebagai batas dunia; dunia tidak punya tepi.
- **Koordinat dunia bisa mencapai ratusan ribu** pada akhir game (float cukup, ada test di r = 3000). Jangan menyimpan koordinat dunia dalam `int`.
- Zoom yang dipakai logic adalah nilai persis, sedangkan front-end memakai zoom yang dihaluskan; selisihnya hanya sesaat setelah menelan sesuatu yang besar atau kena duri.
- Maw dan Apex **tidak pernah dihapus**: kalau tertinggal jauh, `keep_blob_in_range` memindahkannya ke cincin luar layar. Tanpa ini kamu bisa kehilangan satu-satunya jalan menang.
- Blob tidak saling bertabrakan, hanya berinteraksi dengan pemain, jadi blob bisa saling menumpuk (terlihat sebagai gumpalan Hunter yang mengejarmu).
- Duri melempar posisimu keluar dari kontak (lompatan beberapa piksel); kamera mengikuti dengan getaran layar yang menutupinya.
- `DrawPoly` tidak mengisi warna di renderer software headless (CI). Front-end memakai segitiga (`tri()`, `draw_shape()`); garis dan lingkaran aman.
- Bot hanya proxy: mengukur keseimbangan, **bukan** rasa bermain di HP atau di tangan manusia.
- Game ini `order = 60`.

## Langkah implementasi (Implementation steps)

### Prioritas dari diskusi tim
Tiga opsi dari diskusi tim, dan apa yang diputuskan:

- [x] **Opsi A: kecilkan semuanya secara default supaya game lebih lama.** Tidak dipilih sebagai tuas utama. Catatan lama sudah benar: mengecilkan `AG_START_R` hampir tidak mengubah lama game karena blob baru selalu relatif terhadap ukuran pemain. Pengukuran bot di sini menguatkannya: mengubah ukuran makanan dan kepadatan blob nyaris tidak menggeser waktu menang, sedangkan kecepatan menggesernya hampir lurus. Jadi lamanya game diatur oleh `SCREEN_SPEED` (210 px/detik) dan batas waktu (180 detik), dan tantangannya oleh jumlah Hunter dan Spiky per tahap, bukan oleh ukuran awal.
- [x] **Opsi B: jangan batasi skor, supaya game tidak langsung selesai.** Dikerjakan: dunia sekarang tanpa batas dan tidak ada ukuran menang yang tetap. Supaya game tetap punya akhir yang memuaskan, game berakhir karena ditelan, waktu habis, atau menelan the Maw (kemenangan). Skor hanya naik dan memberi hadiah untuk tahap yang dicapai, jadi run yang kalah di tahap 4 tetap lebih bernilai daripada menang cepat di tahap 1.
- [x] **Opsi C: saat kamu begitu besar, kamera zoom out dan ternyata kamu belum yang terbesar** (mengingatkan pada Tasty Planet). Dikerjakan dan menjadi inti game: zoom `(AG_START_R / r)^0.75`, tiap tahap baru memunculkan Apex 2,6x ukuranmu di tepi layar, dan di tahap terakhir muncul the Maw (2,2x), satu-satunya blob yang harus ditelan untuk menang.

### Langkah dari design awal
- [x] 1. Dunia yang bisa di-scroll: dunia tanpa batas, posisi di ruang dunia di logic, kamera mengikuti pemain dan front-end yang mengubah dunia ke layar (`to_screen`). Blob dibuat dan dipakai ulang di cincin sekitar layar.
- [x] 2. Variasi: jenis blob disimpan sebagai enum `kind` di `ag_Blob` (Drifter, Prey, Hunter, Spiky, Apex, Maw). "Beracun" tidak dipakai: Spiky sudah mewakili "menyakitkan kalau disentuh".
- [x] 3. Tahap pertumbuhan: array ambang `STAGE_R` dan tabel bobot `WEIGHTS`; latar berubah warna (palet per tahap), ada banner tahap, dan campuran blob berubah. Musik tidak ditambahkan: game ini hanya memakai efek suara sintetis.
- [x] 4. "Kulit" blob: tepi organik yang bergoyang (poligon dengan jari-jari berubah), mata pada Hunter, Prey, Apex, dan Maw yang menatapmu, gigi pada Maw, bentuk bintang untuk Spiky, jejak di belakang pemain, dan garis kecepatan saat dash.
- [x] 5. Test: ada test untuk setiap jenis blob dan setiap aturan baru (daftar di atas).

## Pseudocode (untuk laporan)
```
PROSEDUR step(input, dt)
    time_left <- time_left - dt; kurangi invuln, dash_left, dash_cd, chain_timer
    gerakkan pemain (kecepatan / zoom; dash x2,3; ditambah dorongan duri)
    JIKA aksi ditekan DAN dash siap DAN r > 1,15 * r_awal MAKA dash (r berkurang 3% luas)
    UNTUK SETIAP blob
        perilaku menurut jenis (Prey kabur, Hunter dan Apex mengejar selama lebih besar, lainnya melayang)
        hubungan <- relation(player.r, blob)
        d <- jarak(blob, pemain)
        JIKA hubungan = DAPAT_DIMAKAN DAN d < player.r - 0.3 * blob.r MAKA
            player.r <- sqrt(player.r^2 + 0.7 * blob.r^2); chain naik; poin bertambah
            JIKA blob adalah Maw MAKA menang, selesai
            JIKA TIDAK munculkan ulang blob di luar layar
        JIKA TIDAK, JIKA hubungan = BAHAYA DAN d < blob.r - 0.3 * player.r MAKA game over
        JIKA TIDAK, JIKA hubungan = MENYAKITKAN DAN tidak kebal DAN menyentuh MAKA
            r berkurang 15% luas (tidak di bawah r_awal), terlempar, kebal 1 detik
        JIKA blob terlalu jauh atau terlalu kecil untuk terlihat MAKA pakai ulang slotnya
            (Apex dan Maw dipindah ke luar layar, tidak dihapus)
    JIKA player.r mencapai ambang tahap berikutnya MAKA
        tahap naik, bonus poin, munculkan Apex (atau Maw di tahap terakhir) di luar layar
    JIKA time_left <= 0 MAKA game over
AKHIR PROSEDUR
```

## Flowchart (untuk laporan)
```mermaid
flowchart TD
    A([Mulai]) --> B["buat pemain dan 120 blob di sekitarnya"]
    B --> C{"loop masih jalan?"}
    C -- tidak --> Z([Kembalikan skor])
    C -- ya --> D["baca input, gerakkan pemain, dash?"]
    D --> E["untuk setiap blob: perilaku sesuai jenis"]
    E --> F{"hubungan dengan pemain?"}
    F -- "dapat dimakan, pusatnya masuk" --> G["tumbuh, chain naik; Maw = menang"]
    F -- "bahaya, menutupi pemain" --> Z
    F -- "berduri dan menyentuh" --> H["kurangi luas, lempar, kebal 1 detik"]
    F -- "tidak ada apa-apa" --> I["blob terlalu jauh atau kecil: pakai ulang"]
    G --> I
    H --> I
    I --> J{"ambang tahap tercapai?"}
    J -- ya --> K["naik tahap, munculkan Apex atau Maw di luar layar"]
    J -- tidak --> L{"waktu habis atau Maw tertelan?"}
    K --> L
    L -- ya --> Z
    L -- tidak --> M[gambar frame] --> C
```

## Konsep kuliah yang dipakai
| Konsep (Pertemuan) | Di mana (file : fungsi) |
|--------------------|-------------------------|
| Input/output (2) | `arcade_poll` membaca `ArcadeInput`; HUD dan banner memakai `snprintf` di `absorb_grow_game.c` |
| Tipe data dan pseudocode (3) | `float` untuk ukuran dan waktu, `int` untuk skor dan penghitung, `bool`; pseudocode dan flowchart di dokumen ini |
| Operator (4) | rumus luas `sqrt(r^2 + 0.7 b^2)`, perbandingan `1.1 * r`, pelambat kecepatan, rumus skor |
| Percabangan (5) | `absorb_grow_relation`, `interact` (telan / ditelan / duri), `switch` jenis di `update_blob` |
| Perulangan (6) | loop atas blob di `absorb_grow_step`, loop memilih kelas blob di `roll_blob`, loop menggambar di front-end |
| Array dan string (9) | `absorb_grow_State.blobs[AG_MAX_BLOBS]`, tabel `STAGE_R[]`, tabel dua dimensi `WEIGHTS[][]`, `STAGE_NAMES[]`, nama tahap di HUD |
| Pointer (10) | `ag_Blob *b` dan `absorb_grow_State *s` dikirim ke `swallow`, `interact`, `update_blob`; `const ag_Blob *` dari `absorb_grow_find` |
| Fungsi (11) | fungsi kecil per aturan: `swallow`, `hurt_by_spike`, `try_dash`, `check_stage`, `recycle_blob`, dan helper murni `absorb_grow_zoom`, `_relation`, `_swallow_points` |
| Fungsi matematika (12) | `sqrtf`, `powf`, `log2f`, `atan2f`, `cosf/sinf` (posisi di cincin), `vec2_*` |
| File, struct, enum (13) | `struct ag_Blob`, `struct absorb_grow_State`, `enum ag_Kind`, `enum ag_Relation` |
| Pencarian (14) | `spawn_special` mencari blob terjauh (nilai maksimum), `absorb_grow_find` pencarian linear |
