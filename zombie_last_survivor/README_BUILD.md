# ZOMBIE: LAST SURVIVOR — PSP (C++ / PSPSDK)

Game Survival Zombie 3D FPS Open World untuk **Sony PSP asli** dan **PPSSPP**.

## Fitur Lengkap yang Diimplementasikan
1. **Dunia Terbuka 160x160m (4x4 Region Culling & Distance LOD):**
   - Wilayah Base Survivor, Hutan Barat, Desa Utara, Jalan Raya & SPBU Timur, Pos Militer Timur Laut.
   - 48 titik loot (kayu, batu, besi, komponen, bibit, makanan, air, perban, medkit, amunisi, BBM, alat servis, senjata).
2. **7 Variasi Jenis Zombie & AI 7-State (`Idle`, `Patrol`, `Detect`, `Chase`, `Attack`, `Search`, `ReactToSound`):**
   - Normal, Runner, Tank, Screamer (teriakan menarik zombie lain), Crawler, Armored, Special.
3. **12 Pekerjaan Survivor & Manajemen Job + Dialog Audio:**
   - Builder, Soldier, Medic, Villager, Farmer, Gatherer, Scavenger, Hunter, Guard, Engineer, Cook, Quartermaster.
4. **12 Struktur Pertahanan Base & Zombie Raid System:**
   - Pagar Kayu, Pagar Besi, Dinding Pertahanan, Gerbang, Pintu Diperkuat, Barikade, Menara Pengawas, Pos Penjagaan, Lampu Pertahanan, Menara Alarm, Generator, Perangkap Duri.
5. **5 Jenis Kendaraan + Fisika & Audio Jarak/Kabin:**
   - Pickup Truck, Sedan, Van, Motorcycle, Military Vehicle (perbaikan, BBM, klakson, tabrak zombie, audio RPM & peredaman kabin).
6. **Sistem Audio Prioritas Real-Time (`sceAudio`):**
   - Mixer 10-channel terpisah untuk Senjata, Zombie, Kendaraan, Dialog 12 Job, Lingkungan/Cuaca, dan Musik dengan slider volume masing-masing.
7. **Cuaca Dinamis, Siklus Siang/Malam, Quest, Inventori, Crafting, dan Save/Load (`SAVE.DAT`).**

## Kontrol PSP / PPSSPP
- **Mode 1 (Default, tekan `SELECT` untuk tukar Mode 2):**
  - `Analog`: Jalan / Kemudi kendaraan
  - `Triangle / Cross / Square / Circle`: Kamera lihat atas/bawah/kiri/kanan
  - `R`: Serang / Tembak (Gas di kendaraan)
  - `L`: Lompat (Rem/Mundur di kendaraan)
  - `D-Pad Kiri`: Toggle Bidik/Zoom (Klakson di kendaraan)
  - `D-Pad Kanan`: Ganti Senjata / Item
  - `D-Pad Atas`: Reload / Pakai Item
  - `D-Pad Bawah`: Interaksi (Ambil Loot / Masuk-Keluar Kendaraan / Rekrut Survivor / Buka Gerbang)
  - `START`: Buka Menu 5-Tab (Inventori & Crafting, Survivor Jobs, Base Defense, Quest, Audio & Save/Load)

## Kompilasi `EBOOT.PBP` & `.ISO`
### Otomatis via GitHub Actions
Push ke GitHub -> workflow `.github/workflows/build-psp.yml` menggunakan `pspdev/pspdev:latest` akan otomatis mengompilasi `EBOOT.PBP` dan `build/zombie_last_survivor.iso` sebagai artifact unduhan.

### Lokal dengan PSPSDK
```bash
cd zombie_last_survivor
make clean
make        # menghasilkan EBOOT.PBP dan zombie_last_survivor.prx
make iso    # menghasilkan build/zombie_last_survivor.iso
```
