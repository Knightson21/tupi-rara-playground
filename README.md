# Tupi & Rara Playground

Game lokal 2-pemain (*local couch co-op & versus*) native Windows berbahasa **C++17** menggunakan **Raylib 5.5** dan **CMake** dengan grafik 2D prosedural penuh warna (tanpa aset gambar eksternal). Mendukung **2 joystick/gamepad sekaligus** beserta **fallback keyboard simultan**.

## Download Langsung (Windows x64)
- **[Unduh TupiRaraPlayground.exe (2.2 MB, Standalone — tanpa perlu DLL tambahan)](https://github.com/Knightson21/tupi-rara-playground/raw/main/dist/TupiRaraPlayground.exe)**
- Tinggal klik dua kali di Windows 10/11 (sambungkan 1–2 gamepad atau langsung main dengan keyboard).

---

## Fitur Lengkap
- **Resolusi 1280×720** dengan virtual framebuffer letterboxed, target **60 FPS**, toggle **Fullscreen (`F11`)**.
- **Sistem Input Universal (`InputManager`):**
  - Deteksi otomatis **Gamepad 0 (Player 1 - Tupi)** & **Gamepad 1 (Player 2 - Rara)**.
  - Fallback keyboard aktif bersamaan untuk pengujian instan.
  - Indikator status koneksi (**Connected** / **Keyboard Mode**) dan lampu tes tombol *live* di Hub.
- **Hub Taman Bermain Interaktif:**
  - Tupi & Rara bebas berjalan, melompat (*Aksi 1*), dan menyapa (*Aksi 2*) untuk mengetes joystick.
  - Berdiri berdua di zona wahana yang sama selama **1.5 detik** (dengan *progress bar*) langsung masuk ke mini-game.
  - Menampilkan **skor & trofi sesi** otomatis pada tiap zona wahana setelah bermain.
- **Menu Jeda Global (`Start` / `Esc` / `P`):** Tersedia di semua mini-game dengan opsi *Resume*, *Restart*, dan *Kembali ke Playground*.

---

## 3 Mini-Game

### 1. Adu Sapi (Versus — 5 Jalur Horizontal)
- Tupi (kiri) vs Rara (kanan), masing-masing **100 HP**.
- Antrean acak (*current* & *next*) berisi 3 tipe sapi: **Sapi Kecil** (cepat, bobot 1, dmg 10), **Sapi Sedang** (sedang, bobot 2, dmg 20), dan **Sapi Besar** (lambat, bobot 4, dmg 35).
- Fisika tabrakan berbasis total bobot kelompok yang saling menempel; sisi lebih berat mendorong mundur barisan lawan.
- **Aksi 2 (Boost, cooldown 8 detik):** Menambah +3 bobot dorongan dan +35% kecepatan sementara selama 3 detik.

### 2. Pertahankan Benteng (Co-op Survivor Top-Down)
- Lindungi **Benteng** di tengah arena (**200 HP**) selama **2 menit (120 detik)** melawan 4 gelombang musuh (*Swarm*, *Raider*, *Brute*).
- **Auto-Attack** otomatis menembakkan proyektil ke musuh terdekat.
- **Aksi 1:** Dash cepat (*invulnerability frames* + cooldown). **Aksi 2 (dekat Benteng):** Repair HP Benteng.
- **EXP & Kartu Upgrade:** Permata EXP tim memicu jeda **Level Up** dengan 3 pilihan kartu upgrade (*Attack Speed+*, *Damage+*, *Move Speed+*, *Multi-Shot*, *Benteng Kokoh*, *Vitalitas*) yang dipilih mandiri oleh kedua pemain.
- **Revive:** Rekan yang tumbang bisa dibangkitkan dengan berdiri di dekatnya selama **2.5 detik**.

### 3. Kabur dari Labirin (Co-op Puzzle Platformer — 3 Level)
- **3 level side-view progresif** (*Menara Kerja Sama*, *Jembatan Jurang*, *Benteng Bertingkat*).
- **Saling Injak (*Head-Stacking*):** Berdiri & ikut terbawa di atas kepala rekan untuk melompat ke platform tinggi.
- **Tombol, Pintu, Jembatan & Kotak Berat:** Dorong kotak dengan **Aksi 2** atau **dorong berdua** untuk menindih tombol lantai.
- Ambil **Kunci Emas**, lalu masuk ke **Pintu Keluar** bersamaan. Menyentuh duri atau jatuh ke jurang langsung *instant restart*.

---

## Kontrol
| Aksi | Player 1 (Tupi) | Player 2 (Rara) |
|---|---|---|
| **Gerak** | Gamepad 0 Left Stick / D-Pad atau `W/A/S/D` | Gamepad 1 Left Stick / D-Pad atau `Arrow Keys` |
| **Aksi 1** | Gamepad 0 `A` (Bawah) atau `F` | Gamepad 1 `A` (Bawah) atau `K` |
| **Aksi 2** | Gamepad 0 `X` (Kiri) atau `G` | Gamepad 1 `X` (Kiri) atau `L` |
| **Pause** | Gamepad `Start` atau `Esc` / `P` | Gamepad `Start` atau `Esc` / `P` |
| **Fullscreen** | `F11` | `F11` |

---

## Cara Build & Menjalankan Tes

### Windows (Visual Studio / MSVC)
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\TupiRaraPlayground.exe
```

### Windows (MinGW / MSYS2)
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/TupiRaraPlayground.exe
```

### Cross-Compile Windows `.exe` dari Linux (MinGW-w64)
```bash
cmake -B build-win64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win64
# Output standalone: build-win64/TupiRaraPlayground.exe
```

### Linux Native & Unit Tests (CTest)
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/TupiRaraPlayground
```
