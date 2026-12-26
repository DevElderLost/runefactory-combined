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

## Belum ada: Vulkan / Turnip / DXVK
Kedua game masih memakai renderer OpenGL ES aslinya. Turnip adalah driver Vulkan, jadi tidak berpengaruh pada OpenGL ES.
Untuk DXVK, runtime tiap game harus bisa memuat `d3d11.dll`/`dxgi.dll`, menyediakan fungsi Windows yang dibutuhkan DXVK,
dan memiliki jembatan Vulkan seperti `runtime/rt_vulkan.cpp` di komodo-project.
