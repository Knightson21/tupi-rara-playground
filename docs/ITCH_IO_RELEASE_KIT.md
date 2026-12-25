# Tupi & Rara Playground v2.24.0 — itch.io & Multi-Platform Release Kit

Panduan siap pakai untuk merilis **Tupi & Rara Playground** ke **itch.io**, **Game Jolt**, dan **GitHub Releases**.

---

## 1. File Siap Upload (Sudah Dikemas!)

| Kebutuhan di itch.io | Lokasi File | Spesifikasi |
| :--- | :--- | :--- |
| **Cover Image (Wajib)** | `docs/itch-assets/cover_630x500.png` | `630 × 500 px` (PNG, Tupi si Tupai & Rara si Kelinci) |
| **Header Banner** | `docs/itch-assets/banner_1280x480.png` | `1280 × 720 px` (PNG, Widescreen uncropped) |
| **HD Cover / Game Jolt** | `docs/itch-assets/cover_hd.png` | `1152 × 864 px` (PNG) |
| **Gallery Screenshots (5–9 gambar)** | `docs/screenshots/01_*.png` .. `09_*.png` | Native `1920 × 1080 px` (1080p MSAA) |
| **Windows x64 Build (Upload ke itch.io)** | `TupiRaraPlayground-v2.24.0-Windows-x64.zip` *(di `dist/` / GitHub Release)* | Berisi `TupiRaraPlayground.exe`, `CARA_BERMAIN.txt`, `LICENSE.txt`, dan `.itch.toml` (auto-launch di itch.io Desktop App!) |
| **Linux x64 Build (Opsional)** | `TupiRaraPlayground-v2.24.0-Linux-x64.tar.gz` *(di `dist/` / GitHub Release)* | Native Linux x64 binary + `.itch.toml` |

---

## 2. Pengaturan Halaman itch.io yang Disarankan

- **Title:** `Tupi & Rara Playground`
- **Short Description / Tagline (EN):**
  `A vibrant 2-player local co-op & versus cartoon amusement park starring Tupi the Squirrel & Rara the Bunny — explore 9 physical attractions including a full classic PvZ-style 50-Level Adventure + 11 Survival Modes, 5-stage 3D LEGO expedition, Wii-style sports & 3D chibi fighting!`
- **Short Description / Tagline (ID):**
  `Game lokal 2-pemain penuh warna bersama Tupi si Tupai & Rara si Kelinci! Jelajahi 9 wahana fisik di taman bermain (termasuk Kebun Zombie PvZ Klasik 50 Level + 11 Survival, Ekspedisi 3D LEGO 5 Stage + Boss, Wii Sports, Duel 3D Chibi & Pico Park Puzzle) — dukung Stik PS3/PS4 & Keyboard!`
- **Classification:** `Games`
- **Kind of project:** `Downloadable`
- **Pricing:** `$0 or donate` (Pay What You Want — sangat direkomendasikan untuk meningkatkan jumlah unduhan awal di itch.io!)
- **Genre:** `Action` / `Adventure` (atau `Party`)
- **Tags (maks 10):**
  `local-multiplayer`, `co-op`, `2-player`, `minigames`, `cartoon`, `3d`, `sports`, `fighting`, `family-friendly`, `raylib`
- **Multiplayer features:** Centang **Local multiplayer**, **Co-op**, **Competitive**, **Same-screen**, **2 players**
- **Input methods:** Centang **Keyboard**, **Mouse**, **PlayStation controller (PS3 / PS4)**

---

## 3. Teks Deskripsi Halaman Toko (Siap Copy-Paste Bilingual EN + ID)

```markdown
### A Little World Full of Big 2-Player Adventures!

Grab a friend, plug in 1 or 2 **PlayStation (PS3 / PS4)** controllers (or share one keyboard!), and join **Tupi the Squirrel** and **Rara the Bunny** in **Tupi & Rara Playground** — a handcrafted local co-op & versus cartoon amusement park built in native C++17 & OpenGL 3.3 (60 FPS, 1080p, zero external dependencies).

#### 🎡 Explore 9 Physical Amusement Park Attractions
Jump straight from the Main Menu into the sunlit park! No boring card menus — walk Tupi & Rara right up to any of the 9 physical attractions:
1. **Kebun Zombie (Classic PvZ Edition — 50 Adventure Levels + 11 Survival Modes!):** Its own classic PvZ Tombstone Menu & Garden Almanac! Play **50 Adventure Levels (1-1 to 5-10)** across 5 Biomes (*Day, Night, Pool, Fog, & Roof + Dr. Zomboss Boss!*), **11 Classic Survival Modes** (5 Normal 5-Flag, 5 Hard 10-Flag, & Pool Endless!), 8 plants, and 7 zombies while Tupi & Rara jump straight into the fray!
2. **Ekspedisi LEGO (5-Stage 3D Bricks Adventure):** Step through the brick temple archway as glossy 3D LEGO minifigure **Tupi "Indy" (Squirrel)** and **Rara "Explorer" (Bunny)** — smash crates, collect Studs, **Hold-to-Build 2× faster together**, outrun a Giant Rolling LEGO Boulder, and battle a **3-Phase Idol Golem Boss**!
3. **Gedung Olahraga (Wii Sports-Style):** 2P **Tennis** (Smash & Lob), Simultaneous Dual-Lane 10-Pin **Bowling**, and Wind-Swept **Archery**!
4. **Duel Taman 3D:** 3D PBR Chibi Tupi & Rara fighting with **14 martial arts styles + Mokujin random mode** across 3 arenas!
5. **Kabur dari Labirin:** 15-stage Pico Park-style co-op puzzle platformer with head-stacking & Stage Select!
6. **Pertahankan Benteng:** Brotato-inspired co-op wave survivor with 6 weapons, shop upgrades & Boss!
7. **Adu Sapi:** Chaotic 5-lane cow-pushing versus battle with Rocket & Golden Cows!
8. **Bola Taman:** Fast 1v1 arcade football with field power-ups!
9. **Rumah Tupi & Rara:** Dress up Tupi & Rara with **11 Hats (including 7 Trophy unlockables), 10 Layered Outfits, 7 Accessories, & 5 Trails** synced across 2D and 3D!

---

### 🇮🇩 Bahasa Indonesia
Ajak teman atau keluarga bermain bersama **Tupi si Tupai** & **Rara si Kelinci** di 1 PC! Mendukung **Stik PS3, PS4, Keyboard, & Mouse** secara otomatis. Dari Menu Utama langsung masuk ke Taman Bermain berisi **9 Wahana Fisik** — termasuk **Kebun Zombie PvZ Klasik (Menu Khusus, 50 Level 5 Dunia + Boss Dr. Zomboss & 11 Pilihan Survival!)**, Ekspedisi 3D LEGO 5 Stage + Boss Rakit, Tenis/Boling/Panahan ala Wii Sports, Duel Chibi 3D, Labirin 15 Stage, Benteng Survivor, Adu Sapi, Bola Taman, & Rumah Kostum.

### 🎮 Controls / Kontrol
- **Player 1 (Tupi — Squirrel/Tupai):** `WASD` Move | `F` Action 1 | `G` Action 2 / Build / Whip | `Space` Jump *(or PS3/PS4 Pad 1)*
- **Player 2 (Rara — Bunny/Kelinci):** `Arrows` Move | `K` Action 1 | `L` Action 2 / Build / Wrench | `Right Shift` Jump *(or PS3/PS4 Pad 2)*
- **Fullscreen:** `F11` | **Pause:** `Esc` / `START`

### 💻 System Requirements
- **OS:** Windows 10/11 (64-bit) or Linux (64-bit)
- **Graphics:** Any OpenGL 3.3+ GPU (runs smoothly even on integrated graphics!)
- **Size:** ~6.6 MB standalone — extract & double-click `TupiRaraPlayground.exe`!
```

---

## 4. Cara Upload ke itch.io (Web atau Butler CLI)

### Opsi A — Via Web Browser (Paling Mudah, 2 Menit)
1. Login ke [itch.io/game/new](https://itch.io/game/new).
2. Isi Title, Description, Tags, dan Multiplayer checklist dari Bagian 2 & 3 di atas.
3. Upload Cover Image: `docs/itch-assets/cover_630x500.png` dan 5–9 screenshot dari `docs/screenshots/`.
4. Di bagian **Uploads**, upload:
   - `TupiRaraPlayground-v2.24.0-Windows-x64.zip` -> centang **Windows**
   - `TupiRaraPlayground-v2.24.0-Linux-x64.tar.gz` -> centang **Linux**
5. Klik **Save & view page**, cek tampilan, lalu ubah Visibility ke **Public**!

### Opsi B — Otomatis via `butler` CLI (Untuk Update Cepat Berikutnya)
```bash
# 1. Login sekali
butler login

# 2. Push build Windows & Linux langsung ke halaman itch.io kamu
butler push TupiRaraPlayground-v2.24.0-Windows-x64.zip USERNAME/tupi-rara-playground:windows-x64 --userversion 2.24.0
butler push TupiRaraPlayground-v2.24.0-Linux-x64.tar.gz USERNAME/tupi-rara-playground:linux-x64 --userversion 2.24.0
```
