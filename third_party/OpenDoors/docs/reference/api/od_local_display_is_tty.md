# `od_local_display_is_tty()`

## Synopsis

```c
BOOL od_local_display_is_tty(void);
```

## Return value

Returns [`TRUE`](../constants/general.md#true) when the active
[Unix local display](../../guides/building.md#unix-operator-display) uses a
TTY. This includes an interactive local login and an output-only operator
display for a socket caller.

Returns [`FALSE`](../constants/general.md#false) for a graphical display,
a disabled or unavailable local display, and the native DOS and Windows
displays. A TTY carrying a caller's standard I/O yields
[`FALSE`](../constants/general.md#false).

The query leaves display selection and terminal settings alone. Call it
after [`od_init()`](od_init.md) to check the selected display. Before any
local display opens, it returns [`FALSE`](../constants/general.md#false).
