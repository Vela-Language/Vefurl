# Third-party notices

Vefurl itself is licensed under the MIT License (see `LICENSE`). The
standalone build contains the following third-party components.

## miniz 3.1.2

- Files: `third_party/miniz/src/miniz*.{c,h}` (compiled statically into
  `vefurl_zip.pyd`; not shipped as a separate DLL).
- Origin: https://github.com/richgel999/miniz (fetched 2027-01-01 via jsDelivr).
- License: MIT / public-domain dual terms. The full notice is in
  `third_party/miniz/LICENSE` (Copyright 2013-2014 RAD Game Tools and Valve
  Software; Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC).
- Used for: DEFLATE compression/decompression, ZIP container parsing and
  writing, CRC-32 checks, ZIP64 structures.

## Vela compiler and runtime

- Vela project: https://github.com/Vela-Language/Vela-Lang
- `vefurl.exe` is built with the Vela compiler (`vela build --boxed`).
- `native/python315.dll` is Vela's clean-room CPython 3.15 C ABI
  compatibility layer, built from Vela-Lang's `vela/cabi_runtime.c`; it is
  not CPython and does not require an installed Python.
- License: Apache License 2.0 (full text copied to
  `third_party/vela/LICENSE.txt`).

## nanosvg

- Files: `third_party/nanosvg/nanosvg.h`, `nanosvgrast.h` (compiled statically
  into `vefurl_zip.pyd` through `native/vefurl_svg.c`).
- Origin: https://github.com/memononen/nanosvg (fetched 2027-01-01 via jsDelivr).
- License: zlib license; full notice in `third_party/nanosvg/nanosvg_LICENSE.txt`.
- Used for: runtime rasterization of the bundled SVG interface icons.

## Lucide Icons

- Files: SVG source icons in `assets/icons/`, copied to `dist/icons/` at build
  time and rasterized at runtime. Icons used: folder, file-text, download,
  file-plus, folder-plus, trash, circle-check-big, arrow-up, archive,
  folder-open, refresh-cw, chevron-right, lock.
- Origin: https://github.com/lucide-icons/lucide (fetched 2027-01-01 via jsDelivr).
- License: ISC; full notice in `third_party/lucide/LICENSE.txt`.

## Windows GDI / GDI+

- `gdiplus.dll`, `gdi32.dll`, `user32.dll`, `comdlg32.dll`, `shell32.dll`,
  `ole32.dll`, `comctl32.dll` are Windows system components used for windowing,
  file dialogs, GDI+ drawing and SVG bitmap compositing. They are not
  redistributed with Vefurl.

## 7-Zip Extra 25.01 (7za.exe, optional multi-format backend)

- File: `third_party/7zip/7za.exe`, copied to `dist/7za.exe` and invoked as a
  separate process for non-ZIP archives.
- Origin: https://www.7-zip.org/a/7z2501-extra.7z (fetched 2027-01-01).
- License: GNU LGPL 2.1+ (some parts BSD); full notice and source link in
  `third_party/7zip/License.txt`. The executable is bundled unmodified.
- Source: https://www.7-zip.org/sdk.html and https://www.7-zip.org/download.html
- Used for: listing/extracting/testing TAR, GZIP, BZIP2, XZ, ZSTD, CAB and 7Z
  archives. Formats not listed by `7za.exe i` (for example RAR/ISO) remain
  unsupported in this build.

## NSIS 3.10 (build-time installer compiler)

- Files: `third_party/nsis/` (not redistributed as part of the application
  payload; used only by `build_installer.ps1` to compile the setup executable).
- Origin: NSIS 3.10 distribution (copied from the local Vfolio toolchain
  2027-01-01).
- License: zlib/libpng for most components, bzip2 for its bzip2 module and
  Common Public License 1.0 for its LZMA module; see `third_party/nsis/COPYING`.
- The generated `Vefurl-Setup-*.exe` includes the NSIS stub/uninstaller and
  the embedded application files listed in `installer/vefurl.nsi`.

## No additional ZIP runtime

Vefurl does not call 7-Zip, Info-ZIP, PowerShell `Compress-Archive`, or
Python `zipfile` at runtime. Compression is provided by the statically linked
miniz code inside the `.pyd`.
