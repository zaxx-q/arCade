# arCade

[![CI Status](https://github.com/zaxx-q/arCade/actions/workflows/release.yml/badge.svg)](https://github.com/zaxx-q/arCade/actions/workflows/release.yml)
[![Release](https://img.shields.io/github/v/release/zaxx-q/arCade?color=blue)](https://github.com/zaxx-q/arCade/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Language: C99](https://img.shields.io/badge/Language-C99-blue.svg)](https://en.wikipedia.org/wiki/C99)
[![Graphics: raylib 6.2](https://img.shields.io/badge/Graphics-raylib%206.2-red.svg)](https://www.raylib.com)

arCade adalah hub arcade berisi kumpulan game yang ditulis dengan C99 prosedural dan raylib 6.2, dibuat untuk proyek tugas kuliah Dasar Pemrograman. Di dalamnya ada background menu berupa kota Synthwave tanpa batas yang beranimasi, dengan simulasi pasir jatuh (falling-sand) sebagai pilihan lain, serta leaderboard lokal yang tersimpan permanen.

Setiap game dipisah menjadi library logic dan front-end raylib. Logic berjalan dengan fixed timestep dan tidak bergantung pada raylib, jadi seluruh proyek bisa di-build dan di-test dalam hitungan detik tanpa membuka window.

---

## Game

<table>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/beat_dodge/GAME.md">Beat Dodge &amp; Catch</a></h3>
      <a href="games/beat_dodge/GAME.md">
        <img src="docs/screenshots/beat_dodge.png" width="188" alt="Screenshot Beat Dodge (mode Dodge)"/>
        <img src="docs/screenshots/beat_dodge_catch.png" width="188" alt="Screenshot Beat Dodge &amp; Catch (mode Catch)"/>
      </a>
      <p align="left">
        Game ritme dengan dua mode yang dipilih lewat tombol besar DODGE / CATCH di layar pilih lagu. Lagunya dibuat dari file MIDI dan dimainkan lewat synthesizer bawaan; rintangan dan ribbon (rangkaian not cepat yang disambung jadi satu pita) jatuh lewat tiga atau empat lane dan sampai di garis bawah tepat pada beat. <b>Dodge:</b> hindari not. Satu objek hanya mengurangi satu nyawa, dan lolos tipis (close call) bernilai dua kali lipat. <b>Catch:</b> berdirilah di lane sebuah not tepat saat ia sampai di garis, jaga combo supaya pengali skor naik sampai x4, dan jaga health.<br/>
        <b>Kontrol:</b> A dan D atau tombol panah kiri dan kanan untuk pindah lane, atau tombol 1 sampai 4 untuk loncat langsung ke sebuah lane. Di layar pilih lagu, tombol M atau klik DODGE / CATCH mengganti mode.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/gritty_golf/GAME.md">Gritty Golf</a></h3>
      <a href="games/gritty_golf/GAME.md">
        <img src="docs/screenshots/gritty_golf.png" width="380" alt="Screenshot Gritty Golf"/>
      </a>
      <p align="left">
        Mini-golf pixel dengan 25 level buatan tangan. Bekukan bola di udara, bidik, atur tenaga, lalu tembak. Kamu hanya punya tiga strike per percobaan, jadi setiap pukulan harus dipikirkan. Progres tersimpan per pemain.<br/>
        <b>Kontrol:</b> Space, Enter, atau klik untuk membekukan bola dan membidik, mengunci sudut, lalu mengunci tenaga dan menembak. R mengulang level, L membuka pilih level, F (dua kali) mengakhiri dan mengirim skor.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/different_color/GAME.md">A Different Color</a></h3>
      <a href="games/different_color/GAME.md">
        <img src="docs/screenshots/different_color.png" width="380" alt="Screenshot A Different Color"/>
      </a>
      <p align="left">
        Dua papan kotak berwarna acak, satu kotak di papan bawah sedikit berbeda warnanya. Temukan kotak itu sebelum 30 detik habis; papan makin besar tiap ronde.<br/>
        <b>Kontrol:</b> Klik kotak yang berbeda di papan atas atau bawah.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/loop_lap/GAME.md">Loop Lap</a></h3>
      <a href="games/loop_lap/GAME.md">
        <img src="docs/screenshots/loop_lap.png" width="380" alt="Screenshot Loop Lap"/>
      </a>
      <p align="left">
        Bolamu berlari sendiri di lingkaran atas. Atur kecepatan dengan rem dan gas supaya lolos dari musuh di lingkaran bawah yang tumpang tindih. Tiap musuh punya kecepatan dan ukuran acak.<br/>
        <b>Kontrol:</b> Tahan mouse di kiri (rem) atau kanan (gas), atau A/D, panah, Spasi. P untuk jeda.
      </p>
    </td>
  </tr>
</table>

<details>
  <summary><b>Game lainnya (14 game, semuanya juga ada di menu hub)</b></summary>
  <br/>

<table>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/echo_maze/GAME.md">Echo Maze</a></h3>
      <a href="games/echo_maze/GAME.md">
        <img src="docs/screenshots/echo_maze.png" width="380" alt="Screenshot Echo Maze"/>
      </a>
      <p align="left">
        Maze-nya gelap dan ada 6 level. Space mengirim ping sonar yang menerangi dinding yang terlihat langsung (lalu tinggal samar sebagai peta), tapi tiap ping memakai baterai dan pemburu buta berlari ke arah suaranya. Cari baterai di jalan buntu, dengarkan langkah kaki, dan capai pintu keluar.<br/>
        <b>Kontrol:</b> WASD atau tombol panah untuk bergerak, Space untuk ping sonar.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/laser_mirrors/GAME.md">Laser Mirrors</a></h3>
      <a href="games/laser_mirrors/GAME.md">
        <img src="docs/screenshots/laser_mirrors.png" width="380" alt="Screenshot Laser Mirrors"/>
      </a>
      <p align="left">
        Klik cermin untuk memutarnya dan membelokkan sinar laser. Tile splitter membagi sinar menjadi dua cabang supaya kamu bisa mengenai semua target di grid.<br/>
        <b>Kontrol:</b> Klik kiri pada cermin kuning untuk memutar.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/ghost_loop/GAME.md">Ghost Loop</a></h3>
      <a href="games/ghost_loop/GAME.md">
        <img src="docs/screenshots/ghost_loop.png" width="380" alt="Screenshot Ghost Loop"/>
      </a>
      <p align="left">
        Setiap ronde berlangsung 8 detik. Saat ronde diulang, percobaan sebelumnya diputar ulang sebagai ghost. Berdirilah di atas tombol lantai pada ronde awal supaya ghost-mu menahan pintu tetap terbuka untukmu di ronde berikutnya.<br/>
        <b>Kontrol:</b> WASD atau tombol panah untuk bergerak.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/absorb_grow/GAME.md">Absorb &amp; Grow</a></h3>
      <a href="games/absorb_grow/GAME.md">
        <img src="docs/screenshots/absorb_grow.png" width="380" alt="Screenshot Absorb &amp; Grow"/>
      </a>
      <p align="left">
        Telan blob yang jelas lebih kecil, lari dari yang jelas lebih besar. Dunianya tak berujung dan kameranya zoom out tiap kali kamu masuk tahap baru (5 tahap), saat blob yang lebih besar muncul dari tepi layar. Di tahap terakhir, telan Maw untuk menang. Hati-hati dengan duri.<br/>
        <b>Kontrol:</b> WASD atau tombol panah untuk bergerak, Space untuk dash.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/sort_it/GAME.md">Sort It</a></h3>
      <a href="games/sort_it/GAME.md">
        <img src="docs/screenshots/sort_it.png" width="380" alt="Screenshot Sort It"/>
      </a>
      <p align="left">
        Tukar posisi bar untuk mengurutkannya sebelum jatah swap habis. Layar menampilkan berapa langkah yang kamu pakai dibandingkan dengan patokan selection sort dan bubble sort.<br/>
        <b>Kontrol:</b> Tombol panah untuk memilih, Space untuk menukar.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/sandbox/GAME.md">Sandbox</a></h3>
      <a href="games/sandbox/GAME.md">
        <img src="docs/screenshots/sandbox.png" width="380" alt="Screenshot Sandbox"/>
      </a>
      <p align="left">
        Mainan falling-sand dengan 34 elemen dan suhu yang benar-benar dihitung: pasir, air, lava yang berubah warna menurut suhunya lalu membatu, api, TNT yang meledak menjadi ratusan percikan ke segala arah, uranium yang memanaskan diri, meleleh, lalu kritis dan menyapu dunia dengan sinar gamma, baja yang menghantar panas dan bata yang tidak, dan lain-lain. Gambar dengan mouse, arahkan pointer untuk melihat suhu, tekan T untuk tampilan termal. Skor = jumlah sel yang terisi saat kamu keluar dengan Esc.<br/>
        <b>Kontrol:</b> Klik atau seret untuk melukis (mouse kanan melukis elemen kedua, awalnya penghapus; klik kanan pada palet menggantinya, X menukar keduanya), klik palet, tombol 0-9, [ ] atau roda mouse untuk memilih elemen, +/- untuk ukuran kuas, Space untuk jeda, C untuk membersihkan, R untuk mereset.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/time_shooter/GAME.md">Time Shooter</a></h3>
      <a href="games/time_shooter/GAME.md">
        <img src="docs/screenshots/time_shooter.png" width="380" alt="Screenshot Time Shooter"/>
      </a>
      <p align="left">
        Waktu hanya berjalan saat kamu bergerak atau menembak. Kalau diam, musuh dan peluru membeku di tempat, jadi setiap langkah adalah keputusan. Empat jenis musuh, wave demi wave, amunisi terbatas, pickup, dan Stasis untuk membekukan dunia sepenuhnya.<br/>
        <b>Kontrol:</b> WASD atau tombol panah untuk bergerak, mouse untuk membidik, klik kiri untuk menembak, Space untuk Stasis.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/post_it/GAME.md">Post It</a></h3>
      <a href="games/post_it/GAME.md">
        <img src="docs/screenshots/post_it.png" width="380" alt="Screenshot Post It"/>
      </a>
      <p align="left">
        Satu post-it kuning di tengah. Miringkan dunia dengan mouse, tempelkan post-it berwarna ke kumpulan post-it di tengah, dan jangan sampai virus merah menyentuh satu pun.<br/>
        <b>Kontrol:</b> Mouse (geser menjauh dari tengah) atau WASD/panah untuk memiringkan dunia, klik atau P untuk jeda.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/master_juggler/GAME.md">Master Juggler</a></h3>
      <a href="games/master_juggler/GAME.md">
        <img src="docs/screenshots/master_juggler.png" width="380" alt="Screenshot Master Juggler"/>
      </a>
      <p align="left">
        Trampolin mengikuti mouse. Pantulkan semua bola berkali-kali sampai berubah warna; makin tinggi level, makin banyak bola. Tiga nyawa. Level terakhirmu disimpan, jadi lain kali kamu lanjut dari sana.<br/>
        <b>Kontrol:</b> Mouse untuk menggeser trampolin (atau A/D), klik atau Spasi untuk memulai level. Di layar pertama, Atas/Bawah atau roda mouse memilih level awal.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/bw_reflex/GAME.md">BW Reflex</a></h3>
      <a href="games/bw_reflex/GAME.md">
        <img src="docs/screenshots/bw_reflex.png" width="380" alt="Screenshot BW Reflex"/>
      </a>
      <p align="left">
        Balok hitam atau putih jatuh. Balik warna dasar tepat waktu supaya warnanya sama saat balok mendarat; tiap balok yang cocok membuat balok berikutnya lebih cepat.<br/>
        <b>Kontrol:</b> Klik atau tombol apa saja untuk membalik warna dasar.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/spike_dart/GAME.md">Spike Dart</a></h3>
      <a href="games/spike_dart/GAME.md">
        <img src="docs/screenshots/spike_dart.png" width="380" alt="Screenshot Spike Dart"/>
      </a>
      <p align="left">
        Lempar paku ke target yang berputar. Paku menancap lalu ikut berputar; kalah kalau paku yang kamu lempar menyentuh paku lama yang sedang lewat di jalur lempar.<br/>
        <b>Kontrol:</b> Klik, Spasi, atau tombol apa saja untuk melempar.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/tower_stacker/GAME.md">Tower Stacker</a></h3>
      <a href="games/tower_stacker/GAME.md">
        <img src="docs/screenshots/tower_stacker.png" width="380" alt="Screenshot Tower Stacker"/>
      </a>
      <p align="left">
        Satu batang bergeser di atas menara. Jatuhkan tepat waktu: bagian yang menjorok dipotong, jadi menara makin sempit. Kalau jatuhnya pas, lebar menara tidak berkurang. Batang datang dari kiri atau kanan secara acak. Setelah kalah, kamu bisa melihat menaramu dulu.<br/>
        <b>Kontrol:</b> Klik, Spasi, atau tombol apa saja untuk menjatuhkan batang, dan untuk lanjut setelah game selesai.
      </p>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <h3><a href="games/new_star/GAME.md">New Star</a></h3>
      <a href="games/new_star/GAME.md">
        <img src="docs/screenshots/new_star.png" width="380" alt="Screenshot New Star"/>
      </a>
      <p align="left">
        Tiap ronde layar menggelap dan satu bintang baru muncul. Klik bintang yang baru saja muncul; kalau yang kamu klik bintang lama, permainan selesai.<br/>
        <b>Kontrol:</b> Klik bintang yang baru muncul.
      </p>
    </td>
    <td width="50%" align="center">
      <h3><a href="games/synthwave_city/GAME.md">Synthwave City</a></h3>
      <a href="games/synthwave_city/GAME.md">
        <img src="docs/screenshots/synthwave_city.png" width="380" alt="Screenshot Synthwave City"/>
      </a>
      <p align="left">
        Terbang bebas di atas kota neon tanpa ujung saat matahari terbenam: sekitar 16 ribu gedung, jalan raya penuh lalu lintas, hologram, dan lagu synthwave 105 BPM, semuanya dibuat dari satu seed. Ada tur otomatis, enam titik pandang, dan tiga suasana (matahari terbenam, tengah malam, Miami). Skor = kilometer yang ditempuh, dicatat ke leaderboard saat kamu keluar dengan Esc; tidak ada game over.<br/>
        <b>Kontrol:</b> WASD atau panah untuk terbang, tahan klik kiri dan seret untuk melihat sekeliling, klik kanan untuk dorongan, roda mouse untuk skala kecepatan, Spasi tur otomatis, 1-6 titik pandang, T ganti suasana, M bisukan musik.<br/>
        <b>Di hub:</b> game ini juga menjadi latar belakang hidup menu: klik latar belakang untuk memainkannya, <code>Esc</code> kembali ke menu.
      </p>
    </td>
  </tr>
</table>

</details>

---

## Hightlights

- Background hub menjalankan Synthwave City secara langsung: drone terbang sendiri di belakang menu, dan klik di background untuk memainkannya. Simulasi falling-sand dengan bak batu (isi sampai penuh, lalu kembang api menyala) ada di background sandbox, lewat tombol kecil di menu atau tombol `B`.
- Skor disimpan di file teks biasa (`scores.txt`) lewat insertion sort, dan pencarian memakai binary search. Game dengan beberapa mode atau level (Beat Dodge & Catch) punya papan skor terpisah per mode, lagu, dan kesulitan. Setiap papan menampilkan skor terbaik tiap pemain (bukan semua percobaan), daftarnya bisa digulir, dan baris pemain yang sedang bermain ditandai.
- Leaderboard online (opsional): tab Online menampilkan skor semua pemain dari server. Apa saja yang dikirim dan cara mematikannya dijelaskan di bagian [Leaderboard online](#leaderboard-online).
- Efek suara hub dan klik ritme dibuat langsung lewat kode (audio tone). Hanya Gritty Golf yang membawa 6 file WAV sendiri.
- Logic di-update pada rate tetap 60 Hz dengan random number generator PCG32, jadi hasil permainan dan replay selalu konsisten.
- Game terdaftar otomatis dari folder `games/` (semuanya tampil di menu sejak awal); folder `deferred/` (kosong) adalah tempat parkir untuk game yang sementara disembunyikan, tampil hanya dengan `arCade --all`. Menambah atau memindahkan game tidak perlu mengubah file source hub yang sudah ada.
- Bisa di-build dan dijalankan di Linux, Windows, dan Android (APK arm64 dengan kontrol sentuh; lihat [docs/ANDROID.md](docs/ANDROID.md)).

---

## Mulai

### Download

Build siap pakai untuk Linux, Windows, dan Android tersedia di [halaman releases](https://github.com/zaxx-q/arCade/releases/latest).

- Windows: Download `arCade-vX.Y.Z-windows-x86_64.exe` lalu klik dua kali.
- Linux: Download `arCade-vX.Y.Z-linux-x86_64`, jalankan `chmod +x arCade-vX.Y.Z-linux-x86_64`, lalu `./arCade-vX.Y.Z-linux-x86_64`.
- Android (8.0 ke atas, HP 64-bit): Download `arCade-vX.Y.Z-android-arm64.apk` di HP dan buka (izinkan pemasangan dari sumber ini). Detail, kontrol sentuh, dan cara membangunnya ada di [docs/ANDROID.md](docs/ANDROID.md).

Seluruh game berupa satu file saja, tanpa zip dan tanpa folder `assets/`: font, suara, tekstur, lagu, dan teks lisensi sudah dikompilasi ke dalam program. Teks lisensi dan atribusi pihak ketiga bisa dibaca dengan `arCade --licenses`.

### Build dari source

Dependencies: CMake 3.25 atau lebih baru, compiler C99 (GCC, Clang, atau MSVC), dan Ninja. CMake mengunduh dan mengompilasi raylib 6.2 pada build pertama.

```bash
# 1. Build dan jalankan unit test tanpa raylib
cmake --preset logic && cmake --build --preset logic && ctest --preset logic

# 2. Build hub game lengkap dengan raylib
cmake --preset dev && cmake --build --preset dev

# 3. Jalankan arCade
build/dev/bin/arCade        # Windows: build\dev\bin\arCade.exe
```

Detail setup per platform (paket MSYS2 di Windows, library dev di Linux) ada di [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

---

## Kontrol hub

| Tombol                  | Aksi                                           |
| ----------------------- | ---------------------------------------------- |
| Up / Down atau W / S    | Memilih game di menu (mouse dan scroll juga bisa) |
| Enter atau klik         | Memulai game yang dipilih                      |
| L                       | Membuka leaderboard (Left / Right atau tombol panah `<` `>` di kiri dan kanan judul game, bisa diklik atau diketuk: ganti game, Up / Down: ganti papan skor game yang punya papan per mode/lagu, PgUp / PgDn atau roda mouse: gulir daftar, Tab: pindah antara tab Online dan skor lokal, R: segarkan tab Online, O: matikan skor online) |
| N                       | Mengganti nama pemain (saat hub dibuka, kolom nama sudah terisi nama terakhir yang bermain: cukup tekan Enter, atau ubah dulu) |
| B atau tombol kecil di kanan atas | Menukar latar belakang menu antara kota (Synthwave City) dan sandbox |
| M                       | Membisukan lagu kota (di latar belakang kota) |
| Klik di latar belakang kota (di luar panel menu) | Menyembunyikan menu dan memainkan Synthwave City (WASD terbang, seret mouse untuk menoleh, Spasi tur, 1-6 titik pandang, T suasana) |
| Esc                     | Saat terbang di kota: menampilkan menu lagi. Di menu: keluar dari hub (di dalam game lain: kembali ke menu) |
| F11                     | Menyalakan atau mematikan layar penuh tanpa border (borderless), di hub dan di semua game |

Ukuran window bebas: window bisa ditarik ke ukuran apa saja (minimal 640 x 360), dipaksa layar penuh oleh window manager, atau dipindah ke layar penuh dengan `F11`. Layar 1280 x 720 diskalakan seragam sebesar mungkin lalu ditaruh di tengah, jadi teks tetap tajam dan tidak ada yang melar; latar belakang, grid, bar HUD, dan Synthwave City memenuhi seluruh window, juga saat rasio window bukan 16:9. Mouse tetap tepat di semua ukuran.

Latar belakang bawaan adalah Synthwave City, dengan drone yang terbang sendiri di belakang menu. Tombol kecil "switch to sandbox" (atau `B`) menukarnya ke latar belakang sandbox, tempat klik kiri menggambar pasir dan klik kanan menggambar air. Di sisi kanan sandbox ada bak batu yang bisa diisi dengan pasir atau air. Kalau penuh, kembang api menyala di atasnya dan menu menampilkan pesan "tub full!"; beberapa detik kemudian bak dikosongkan dan ditutup lagi, jadi bisa diisi berulang kali (lihat [docs/DEFERRED.md](docs/DEFERRED.md)).

Flag command line:

```bash
arCade --list                # Menampilkan game yang tampil di menu hub (folder games/)
arCade --list --all          # Menampilkan juga game yang diparkir (folder deferred/, saat ini kosong)
arCade --all                 # Menjalankan hub dengan game yang diparkir sudah ada di menu (untuk developer)
arCade --version             # Menampilkan informasi versi
arCade --size 1920x1080      # Membuka window dengan ukuran tertentu (default 1280x720); pada smoke run: ukuran frame
arCade --fullscreen          # Mulai dalam layar penuh tanpa border (F11 menukarnya saat berjalan)
arCade --smoke all           # Menjalankan pengecekan headless otomatis untuk semua game, termasuk yang ditunda
arCade --smoke <id>          # Menjalankan pengecekan headless untuk satu game
```

---

## Leaderboard online

Tab Online di leaderboard menampilkan skor semua pemain dari server. Fitur ini opsional dan aktif secara bawaan kalau libcurl tersedia. Kalau aktif, tombol `L` membuka leaderboard langsung di tab Online, pada game yang sedang dipilih di menu, dan `Tab` pindah ke skor lokal.

Saat game pertama kali dibuka, layar pemberitahuan menjelaskan apa yang dikirim: nama pemain, game, skor, dan ID install acak dari server, hanya untuk permainan sejak saat itu. Alamat servernya juga tertulis di layar itu. Pemain bisa mematikan fitur ini di sana sebelum ada yang terkirim, dengan `N` atau `Esc`. Setelah itu pun bisa dimatikan kapan saja lewat tab Online (`O`), atau dengan menambahkan baris `online|enabled|0` ke `state.txt` di folder data. Mematikannya juga membuang skor yang masih mengantre.

Skor ditulis ke antrean di disk lebih dulu, lalu dikirim satu per satu di latar belakang, jadi game tidak pernah menunggu server. Kalau server tidak terjangkau, skor dikirim nanti, dan tabel terakhir yang diterima tetap bisa dilihat. Skor online bergantung pada kejujuran klien, karena kode game publik dan file di komputer pemain bisa diubah. Server hanya membatasi skor ke nilai yang mungkin di tiap game.

Fitur ini memakai libcurl (opsional, lihat [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)); tanpa libcurl game tetap dibangun, hanya tanpa tab Online. Paket rilis untuk Linux dan Windows sudah membawa libcurl di dalam programnya, jadi tidak ada yang perlu dipasang. Di Linux, game memakai file sertifikat CA sistem (paket `ca-certificates`) untuk memeriksa server, dan kalau file itu tidak ada, tab Online tampil offline. Servernya (Cloudflare Worker + D1) ada di repositori terpisah, `zaxx-q/arcade-leaderboard-server`, supaya repositori ini hanya berisi C.

---

## Arsitektur

Aturan game dan rendering dipisah dengan tegas:

```
app/ (hub menu, leaderboard, smoke runner)
 └── games/<id>/<id>_game.c    (menggambar dan membaca input dengan raylib)
      ├── core/gfx/            (setup window, frame timing, helper menggambar)
      └── games/<id>/<id>_logic.c (C99 tanpa raylib: state, collision, scoring)
           └── core/src/       (RNG, input monkey, sandbox engine, leaderboard)
```

Layer logic di `games/<id>/<id>_logic.c` tidak pernah meng-include `raylib.h`. Pemisahan ini memungkinkan testing headless di CI dan membuat aturan inti bisa dites terpisah dari raylib.

Detail kontrak loop game ada di [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

---

## Dokumentasi

- [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md): setup toolchain, perintah build yang sering dipakai, dan roadmap.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): struktur sistem dan keputusan desain.
- [docs/ADDING_A_GAME.md](docs/ADDING_A_GAME.md): cara membuat game baru dengan script scaffolding.
- [docs/DEFERRED.md](docs/DEFERRED.md): folder `deferred/` (tempat parkir), cara menyembunyikan atau mengembalikan game, dan latar belakang hub.
- [docs/SANDBOX.md](docs/SANDBOX.md): aturan cellular automata dan cara menambah material baru.
- [docs/RELEASING.md](docs/RELEASING.md): konvensi tag dan workflow rilis.
- [docs/REPORT_GUIDE.md](docs/REPORT_GUIDE.md): pemetaan kebutuhan tugas kuliah ke lokasi kode.
- [docs/raylib_subset.md](docs/raylib_subset.md): signature subset API raylib 6.2 yang dipakai di semua game.

---

## Lisensi

Proyek ini dirilis di bawah [MIT License](LICENSE). Pemberitahuan lisensi pihak ketiga ada di [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
