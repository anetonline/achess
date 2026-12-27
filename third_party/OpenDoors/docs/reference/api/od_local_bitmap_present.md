# `od_local_bitmap_present()`

Presents a complete indexed frame in the active local bitmap.

## Synopsis

```c
int od_local_bitmap_present(tODBitmap *bitmap, const tODBitmapFrame *frame);
```

The door draws into its own buffer and supplies a
[`tODBitmapFrame`](../types.md#todbitmapframe). Rows run top to bottom.
Each byte is a zero-based index into the palette. Provide exactly the
number of RGB entries specified at open. The row stride is in bytes and
may include padding. The minimum buffer length is
`(height - 1) * stride + width` bytes.

OpenDoors consumes pixels and palette together before returning and
retains the rendered frame for repainting. The door can reuse or free
its source data as soon as the call returns.

The result is `OD_BITMAP_OK` or `OD_BITMAP_ERROR`. Invalid frame
geometry or an out-of-range palette index leaves the previous frame
intact. Call on the door thread with a handle returned by
[`od_local_bitmap_open()`](od_local_bitmap_open.md).
