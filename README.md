# Rune Factory 3 & 4 Special, port Android dalam satu APK

Perlu game versi PC (Steam) milik sendiri. Tidak ada file game di repo ini.

## Build
Push ke GitHub, workflow `build` menghasilkan artefak `runefactory-port-apk`.
Lokal: `ANDROID_HOME=... bash android/build.sh`

## Pakai
1. Beri akses semua file.
2. Pilih folder game. RF4 dikenali dari `RF4S.exe`, RF3 dari `Rune Factory 3 Special.exe`.
3. Jalankan game.

Save dari aplikasi lama tidak pindah otomatis (nama paket berbeda): ekspor zip di aplikasi lama, lalu impor di sini.

## Susunan
- `games/rf3`, `games/rf4`: penerjemah dan runtime masing-masing (`librf3.so`, `librf4.so`, proses terpisah)
- `android/`: layar utama dan bagian Java kedua game

## Vulkan / DXVK / Turnip (eksperimen, hanya RF3)
Belum pernah dites di perangkat. RF4 tetap OpenGL ES.

1. Taruh `d3d11.dll` dan `dxgi.dll` DXVK x64 di `<folder RF3>/dxvk/`.
2. Opsional: isi paket driver Turnip (`meta.json` dan `.so`) di `<folder RF3>/turnip/`.
3. Nyalakan sakelar "Vulkan / DXVK", jalankan, lalu cek "Lihat log".

Baris `not written: ...` di log adalah fungsi Windows yang belum ada di runtime.
Gambar quick bar di layar kedua diambil dari renderer OpenGL ES, jadi bisa kosong di mode DXVK.

## Ukuran layar
- 544p: RF3 960x544 (atau selebar layar bila wide), RF4 mengikuti bentuk layar.
- Wide (RF3, eksperimen): game diberi layar sebentuk layar HP. Posisi UI dan gambar quick bar di layar kedua bisa bergeser.
- Berlaku saat game dijalankan berikutnya.
