# `od_local_bitmap_open()`

Switches the existing local window from text to bitmap mode.

## Synopsis

```c
int od_local_bitmap_open(const tODBitmapMode *mode, tODBitmap **out);
```

Call after [`od_init()`](od_init.md), on the thread that runs the door.
One bitmap can be open per door session. The window keeps its size and
fits the requested display aspect ratio inside its client area. The
text surface retains its cells, cursor, and status line for restoration.

Set the logical pixel dimensions and aspect ratio in
[`tODBitmapMode`](../types.md#todbitmapmode). Set both aspect dimensions
to zero to use the logical pixel dimensions as the aspect ratio. The
first supported pixel format is `OD_BITMAP_INDEX8`, with 1–256 palette
entries.

```c
const tODBitmapMode pit_mode = {640, 200, 4, 3, OD_BITMAP_INDEX8, 16};
tODBitmap *bitmap;
int result = od_local_bitmap_open(&pit_mode, &bitmap);
```

The function returns `OD_BITMAP_OK` and fills `*out` on success.
`OD_BITMAP_UNAVAILABLE` means the current operator display or the requested
format or mode lacks support. A door can offer ANSI in this case.
`OD_BITMAP_ERROR` indicates invalid arguments, a session that has yet
to initialize, an already open bitmap, or a failure setting up the mode.
On failure `*out` is null when `out` was supplied.

Bitmap mode is available in in-process X11 and Wayland windows and in
[Windows console doors using GDI](../../guides/building.md#windows-operator-display).
A door can use the operator window during a local login or a remote call.
During a call the caller continues to receive terminal output over the
connection. The APIs are present in builds without those backends.

See [`od_local_bitmap_present()`](od_local_bitmap_present.md),
[`od_local_bitmap_wait()`](od_local_bitmap_wait.md),
[`od_local_bitmap_set_pointer_visible()`](od_local_bitmap_set_pointer_visible.md), and
[`od_local_bitmap_close()`](od_local_bitmap_close.md).
