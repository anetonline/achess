# `od_local_bitmap_close()`

Closes bitmap mode and restores the text surface in the same local window.

## Synopsis

```c
void od_local_bitmap_close(tODBitmap *bitmap);
```

OpenDoors reactivates the text display, including its cursor and status
line, and releases the retained bitmap. The handle expires when it is
closed. A null handle is allowed. Call on the door thread.

[`od_exit()`](od_exit.md) also releases an open bitmap when the door
ends. See [`od_local_bitmap_open()`](od_local_bitmap_open.md).
