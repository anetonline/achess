# SyncTERM console

This source subset comes from SyncTERM revision
`ab8ba73905f5a54314bc719be2183b5fea0a4e25` in
[Deuce/syncterm](https://gitlab.synchro.net/Deuce/syncterm).
It includes the console and the CMake modules, utility sources, and text tables
required to build it. The copy omits the SyncTERM application, its test suites,
and the font catalogs.

`cp437.h` contains the `font_0_8x16` and `codepage_0_mapping` arrays from
`src/fonts/builtin/st_builtin_font_data.c` at the same revision. See
`LICENSE` and `src/text/unicode_text/LICENSE.UNICODE` for the notices.

OpenDoors adjusts GDI pointer visibility to apply to the client area of the
window. Windows handles the pointer over the frame and title bar.
