# Linux window script

`src/script.c` reads a line-based script to drive the Linux window with input, actions, screenshots, and waits.

| Command | After command | Action or wait | Ends wait |
| --- | --- | --- | --- |
| `wait` | Node name prefix | Waits for an accessibility node whose name matches the prefix (`access_named(..., true)`). | Matching node appears, or 30 s timeout. |
| `tap` | Exact node name | Waits until the accessibility node with that exact name (`access_named(..., false)`) can be pressed (`app_reach_of`: there, not disabled, not covered, in view, a control) at one place for 250 ms (`app_reach_rested`) and `!app->dirty && !app->again`, then records `actions_sent` and `driver.applied`, and calls `app_tap`. | The node could be pressed for 250 ms, or 30 s timeout, which says why it cannot. |
| `value` | `<name> =<val>` or `<name> = <val>` | Waits until the node with exact name `<name>` exists and `access_value` equals `<val>` (splits at first `" ="` and skips one space after `=`). | Exact node and value match, or 30 s timeout (also if `" ="` is missing). |
| `type` | Text shorter than `sizeof text.text` | Sends a `wayland_input_text` event with `caret` at the end via `app_input`; fails if too long. | No wait. |
| `key` | Optional `Control+` plus `a`–`z` or `Tab`, `Return`, `BackSpace`, `Left`, `Right`, `Up`, `Down`, `Home`, `End`, `Delete`, `Escape`, `space` | Sends press and release `wayland_input_key` events via `app_input` (`wayland_control` if `Control+`; `text` `" "` for `space`); fails if unrecognized. | No wait. |
| `wheel` | `N` or `N X Y`: `N` non-zero base-10 integer, `-100` to `100`; `X Y` a place inside the window, in the pixels of a `shot` | Moves pointer to `X Y`, without them to the window center, sends `wayland_input_scroll` there with `caret = N * 640`, and sets `app->dirty = true`; fails if invalid or out of range. | No wait. |
| `pasteable` | None (ignored) | Waits until `wayland_pasteable(app->window)` is true. | `wayland_pasteable` returns true, or 30 s timeout. |
| `answered` | None (ignored) | Waits until `client_report()` has `actions_sent` and `driver.applied` above the last `tap`'s recorded values, with `!app->dirty && !app->again`. | Both counters advance and window is clean, or 30 s timeout. |
| `drawn` | None (ignored) | Waits while `app->frames` equals its value at line start and `app->dirty \|\| app->again`. | `app->frames` advances, `!app->dirty && !app->again`, or 30 s timeout. |
| `maximize` | None (ignored) | Saves `app->size` as `before` and calls `wayland_toggle_maximized(app->window)`. | No wait. |
| `resized` | None (ignored) | Waits while `app->size.buffer_width` and `buffer_height` both match `before` (saved by `maximize`, zero initially). | Either buffer dimension differs from `before`, or 30 s timeout. |
| `still` | None (ignored) | Waits while `app->dirty`, `app->again` or `client_next_at(true)` says that a later frame is due, for example in the fade of a press's ring. | Nothing moves any more and no frame is due, or 30 s timeout. Use it before a `shot` whose picture or digest is compared. |
| `shot` | Optional output path (defaults to `app->options.shot`) | `app_script_step` returns true while waiting; `app_script_capture` calls `app_save` when `!app->again` and a path is set. | The frame was handed to `app_save` (a file that cannot be written is not noticed), or 30 s timeout (also if no path is set). |
| `upload` | None (ignored) | Calls `app_upload_replay(app->options.upload)`; fails if it returns false. | No wait. |
| `quit` | None (ignored) | Marks the script done. | No wait. |

Empty lines, lines starting with `#`, and lines of `app_line_bytes` or more bytes are skipped; scripts must be shorter than `script_bytes - 1` (16383) bytes, and each line has a 30 s (`deadline_micros = 30000000`) deadline. After a timeout or an unknown command the script stops as failed; a line that begins with a space fails as an unknown command.
