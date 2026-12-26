# Tools

What the port is built and tested with, on Windows.

- [decomp-toolkit](https://github.com/encounter/decomp-toolkit) v1.9.1, `dtk-windows-x86_64.exe`, as `bin/dtk.exe`.
  SHA-256: `1782c628bbd13dc4ecd831ab33d96d5c818e7331942a89a7d344bfd148c78f6a`.
- devkitPro in `C:\devkitPro`: devkitPPC, wut and the Wii U tools, with the libraries wiiu-curl, wiiu-mbedtls, ppc-brotli, ppc-zlib and libmocha.
- Python 3.12. Pillow is only needed by `tools/make_font.py` and `tools/make_icon.py`.
- [CafeGLSL](https://github.com/Exzap/CafeGLSL) 1.0.0-rc1 in `bin/cafeglsl`, only to change the shaders (`tools/make_shaders.py`).

## Tests

    python -m unittest tests.test_split

Most tests run the port in [Cemu](https://cemu.info), hidden, and need your own copy of the game. They use a Cemu of their own in `build/cemu`:
`Cemu.exe`, `resources`, `gameProfiles` and a folder `portable` with a `settings.xml` that names no games. With `FF4TAY_CEMU=cemu2` they use the one in
`build/cemu2`, to run two at the same time.
