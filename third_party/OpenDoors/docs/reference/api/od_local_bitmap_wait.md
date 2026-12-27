# `od_local_bitmap_wait()`

Retrieves the next input or close event from the active local bitmap.

## Synopsis

```c
int od_local_bitmap_wait(tODBitmap *bitmap, tODBitmapEvent *event,
                         tODMilliSec timeout);
```

Zero polls the window queue. [`OD_NO_TIMEOUT`](../constants/general.md#od_no_timeout)
waits indefinitely. Other values specify a maximum wait in milliseconds.

The function returns `OD_BITMAP_OK` when it fills the
[`tODBitmapEvent`](../types.md#todbitmapevent), `OD_BITMAP_TIMEOUT` on
an empty poll or expired wait, or `OD_BITMAP_ERROR` on failure. It uses
the same character bytes and extended-key values as
[`od_get_input()`](od_get_input.md). Mouse coordinates are zero-based
logical pixels. Coordinates in the window margins or outside the image
are reported as `-1`. Mouse events report the currently held buttons
and, for wheel events, signed horizontal and vertical changes.

During a remote call, this function reads the operator window. Use
[`od_get_input()`](od_get_input.md) to retrieve caller input from the
session queue while bitmap mode is open.

A window-close request produces one `OD_BITMAP_CLOSE` event. Call
[`od_local_bitmap_close()`](od_local_bitmap_close.md) to return to text,
or let [`od_exit()`](od_exit.md) end the session. Presenting or waiting
again after the close event returns `OD_BITMAP_ERROR`. Call on the
door thread. Callbacks invoked while waiting should return before using
the bitmap API.
