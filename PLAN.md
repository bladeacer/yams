# PLAN

yams is a terminal media screensaver in C (ncursesw, chafa, ffmpeg, playerctl)
at 1.0.0. It builds with meson through a Makefile, and checks each change with
`make test` (cmocka unit tests, valgrind for memory profiling). This plan runs
v1.1.0 to v1.4.0: repo and build hygiene carried over from the closed audit in
`plan.md`, then config and CLI, then docs and UX consistency. Every change
follows AGENTS.md, and the `Check:` target on a feature is the local run.

P0 bugs and most P1 code-health work from `plan.md` are done. The items below
carry the remaining unchecked work forward. `plan.md` stays as the audit
record until this plan closes; then it is deleted.

## v1.1.0

### fix(build): Layering and header hygiene

Files:
- edit `include/ui.h`
- edit `include/art_manager.h`
- edit `include/metadata.h`
- edit `include/player_backend/player_backend.h`
- edit `src/layout.c`

Check: make test

- [x] Move the `reset_art` and `get_last_metadata_change_time` declarations
  from `include/ui.h` into `include/art_manager.h`, and include
  `art_manager.h` where they are used.
- [x] Return a "layout changed" bool from `src/layout.c` window creation and
  let callers trigger `reset_art()` and `expire_art_debounce()`, instead of
  the low-level layer calling into the art manager.
- [x] Move the `stdbool` include in `include/metadata.h` inside the include
  guard.
- [x] Replace `#pragma once` in `include/player_backend/player_backend.h`
  with include guards, so every header uses guards.
- [x] Name or drop the magic key codes mixed with `KEY_*` enums in
  `handle_keypress` (`src/main.c`), including the 410 `KEY_RESIZE` value that
  resize handling swallows.

### fix(build): Repo hygiene

Files:
- edit `.gitignore`
- edit `include/debug.h`
- edit `README.md`
- edit `src/render_utils.c`
- delete `builddir/` (local, not tracked)

Check: make test

- [x] Add `builddir/` to `.gitignore` and delete the stale local tree, which
  holds objects for a removed img2ascii feature.
- [x] Move the `yams.log` target of `init_debug` from the process CWD to
  `${XDG_STATE_HOME:-~/.local/state}/yams/`.
- [x] Pick one canonical repository URL (README says the project moved to
  GitHub) and fix the clone URL in `README.md` and the fallback screen URL in
  `src/render_utils.c`, which still point to Codeberg.
- [x] Commit the deletion of `tofix.md`, which the working tree already shows
  as deleted.

### fix(build): Build config drift

Files:
- edit `meson.build`
- edit `flake.nix`
- edit `Makefile`

Check: make test

- [x] Emit the version from `meson.build` as a `#define` so the binary knows
  its version, and read that version in `flake.nix` instead of the hardcoded
  1.0.0.
- [x] Separate `-DNDEBUG` from the `logging` meson option, so disabling
  logging no longer disables assertions. Review the `COMMON_FLAGS` copy in
  the Makefile.
- [x] Fix the Makefile quirks: `run` always depends on clean plus build, the
  `test` target hides meson reconfigure errors with `2>/dev/null`, `install`
  does `rm -rf build` unconditionally, and the `ps` target's `pgrep -n yams`
  can match the installed release binary instead of the dev one.

## v1.2.0

### test: Cover the untested units

Files:
- edit `tests/` (new test files for art manager and backend)
- edit `tests/test_art_cache.c`

Check: make test

- [ ] Cover the art manager retry and debounce state machine: the
  `update_and_render_art` state transitions, the retry delays (1000, 2000,
  5000, 10000, 30000), and the fallback text paths.
- [ ] Cover backend arg construction in `mpris_spawn_stream` through a small
  injection point for `execvp`, and the `has_player` list parsing.
- [ ] Cover the `download_to_cache` failure paths, with a stub server or a
  local `file://` URL.
- [ ] Replace the `system("rm -rf '%s'")` teardown in `tests/test_art_cache.c`
  with an `nftw` remove walk, so tests shell out no longer.

### feat(config): Config file

Files:
- create `src/config_file.c`
- edit `include/config.h`
- edit `src/config.c`
- edit `src/utils.c`
- edit `tests/test_config.c`

Check: make test

- [ ] Read `${XDG_CONFIG_HOME:-~/.config}/yams/config` in plain `key = value`
  form with keys `art_mode`, `seek_interval`, `art_debounce`, and `player`.
  Ignore unknown keys with a debug log.
- [ ] Clamp imported values to the existing ranges: art mode 0 to
  `ART_MODE_COUNT - 1`, seek interval 1 to 60, debounce 0 to 5000 with
  default 200, player name 64 characters.
- [ ] Write the file atomically (temp file plus rename) on preference change,
  debounced so selector churn does not thrash disk. Keep runtime-only state
  (status messages, retry timers) out of the file.
- [ ] Cover load, save round trip, and clamping on import in
  `tests/test_config.c`.

### feat(config): CLI flags and man page

Files:
- edit `src/main.c`
- create `docs/yams.1`
- edit `meson.build`
- edit `Makefile`

Check: make test

- [ ] Add `getopt_long` parsing in `main()`, which takes no arguments today:
  `--help`, `--version`, `--player NAME`, `--art-mode MODE` (the 24 names in
  `art_modes`), `--interval N`, `--cache-dir PATH`, `--config PATH`, and
  `--log-file PATH`. Error to stderr with a nonzero exit on unknown flags.
- [ ] Order precedence: CLI flags override config file values, and config
  file values override defaults.
- [ ] Install the man page `yams.1` through `install_data` in `meson.build`
  and the Makefile install paths. Source its key section from the keymap
  table (see the docs feature in v1.3.0).

## v1.3.0

### docs: Ship a tldr page

Files:
- create `docs/tldr/yams.md`
- edit `meson.build`
- edit `README.md`

Check: make test

- [ ] Write `yams.md` in tldr-pages format from the on-disk keymap: start,
  `q` quit, Space play/pause, `h`/`l` prev/next, `j`/`k` seek, `+`/`-`
  interval, `s` set interval, `a` art selector, `p` player selector, `r`
  refresh, `c` clear cache, `?` help. Keep ASCII art and backtick commands
  only.
- [ ] Install to `${PREFIX}/share/yams/tldr/` via `install_data` in
  `meson.build`, so tealdeer picks it up through a `custom_pages` entry and
  updates of the standard pages never wipe it.
- [ ] Document the tealdeer `custom_pages` snippet and the GNU tldr
  `TLDR_PAGES_DIR` alternative in `README.md`.

### docs: One keymap table

Files:
- edit `include/config.h` (or a new `include/keymap.h`)
- edit `src/main.c`
- edit `src/render_utils.c`
- edit `docs/yams.1`
- edit `docs/tldr/yams.md`

Check: make test

- [ ] Define one static `{key, description, pane_visible}` table from the
  help overlay's `HELP_L` macro and render the overlay and the metadata pane
  hints from it, so the two lists stop drifting. The pane hints omit the `j`
  and `k` descriptions today.
- [ ] Export the table so the man page and the tldr page stay in sync from
  one source, manually or generated.

### fix(ui): README known issues

Files:
- edit `src/terminal.c`
- edit `src/art.c`
- edit `src/ui.c`
- edit `README.md`

Check: make test

- [ ] Remove the tmux known issue from `README.md` when the fix lands:
  investigate the focus-away case where exit needs `Ctrl+C` instead of `q`.
  Check ncurses key state and the bracketed paste handling that `init_ui`
  disables, with mouse and paste state after focus events.
- [ ] Remove the sixel known issue from `README.md` when the fix lands:
  query real terminal cell pixels (CSI 16 t, or tmux passthrough) in the
  sixel path instead of the fixed 10 by 20 cell geometry, and scale the
  geometry so rendered sixel art matches larger screen resolutions.
- [ ] Remove the last-active-player known issue from `README.md` when the fix
  lands: switching to Auto clears the player name; investigate playerctl
  `--player` follow semantics and reset the follow mode beyond
  `maintain_subprocesses`.
- [ ] Apart from removing a fixed known issue, do not modify `README.md` in
  this feature. Each fix above removes only its own entry from the Known
  Issues section.

## v1.4.0

### feat(ui): Smaller niceties

Files:
- edit `src/player_backend/player_backend.h`
- edit `src/player_backend/player_backend_mpris.c`
- edit `src/main.c`
- edit `src/panes.c`
- edit every source file (licence headers)

Check: make test

- [ ] Wire the unused `set_volume` backend slot to `playerctl volume` and add
  volume keys, probably `[` and `]`.
- [ ] Add manual lyrics scrolling with a scroll offset in `src/panes.c`,
  resolving the `j`/`k` conflict (scroll keys only when the lyrics pane has
  focus, or use PageUp and PageDown). The active synced line already
  auto-scrolls.
- [ ] Add `SPDX-License-Identifier: MIT OR Apache-2.0` headers across the
  sources, to match the dual licence that today lives only at the repository
  level.
- [ ] Decide on the default keypress behaviour: any printable key opens help
  today, which blocks that key as a filter target for future features.

### feat(backend): Native MPRIS via GDBus (deferred, needs its own decision)

Files:
- edit `src/player_backend/player_backend.c`
- create `src/player_backend/player_backend_gdbus.c`
- edit `src/main.c`
- edit `README.md`

Check: make test

- [ ] Confirm the decision point before starting: swap the playerctl
  subprocess backend for GDBus (own name watcher for
  `org.mpris.MediaPlayer2.*`, `PropertiesChanged` subscription, seek and
  play calls through the MPRIS interface), keeping the `PlayerBackend`
  vtable so it is a drop-in for `parse_chunk` and `spawn_stream`. glib is
  already a dependency through chafa.
- [ ] Remove the subprocess lifecycle, the truncated-list read, the framing
  bug class, and playerctl as a runtime dependency, and update the README
  dependency table.

### docs: Close the audit

Files:
- delete `plan.md`

- [ ] Delete `plan.md` once every item above is checked or moved here, so the
  repository keeps one plan file.
