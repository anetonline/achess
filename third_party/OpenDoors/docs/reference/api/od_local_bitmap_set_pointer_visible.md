# `od_local_bitmap_set_pointer_visible()`

Controls the OS mouse pointer over the bitmap window's drawing area.

## Synopsis

```c
int od_local_bitmap_set_pointer_visible(tODBitmap *bitmap, BOOL visible);
```

## Description

The OS pointer starts visible. Pass
[`FALSE`](../constants/general.md#false) to hide it over the bitmap window's
drawing area, or [`TRUE`](../constants/general.md#true) to show it again. The pointer remains
available elsewhere, including the title bar and window borders. Mouse
movement, buttons, and wheel input remain available through
[`od_local_bitmap_wait()`](od_local_bitmap_wait.md). Closing bitmap mode
restores the text display's pointer.

## Return value

Returns `OD_BITMAP_OK` on success, `OD_BITMAP_UNAVAILABLE` if the backend
cannot control the pointer, or `OD_BITMAP_ERROR` for an invalid handle,
a closing window, or a display failure.

## Example

```c
if (od_local_bitmap_set_pointer_visible(bitmap, FALSE) == OD_BITMAP_OK) {
    /* Draw a pointer into your frames using the reported mouse position. */
}
```
