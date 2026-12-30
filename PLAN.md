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

- [x] Read `${XDG_CONFIG_HOME:-~/.config}/yams/config` in plain `key = value`
  form with keys `art_mode`, `seek_interval`, `art_debounce`, and `player`.
  Ignore unknown keys with a debug log.
- [x] Clamp imported values to the existing ranges: art mode 0 to
  `ART_MODE_COUNT - 1`, seek interval 1 to 60, debounce 0 to 5000 with
  default 200, player name 64 characters.
- [x] Write the file atomically (temp file plus rename) on preference change,
  debounced so selector churn does not thrash disk. Keep runtime-only state
  (status messages, retry timers) out of the file.
- [x] Cover load, save round trip, and clamping on import in
  `tests/test_config.c`.

### fix(config): CLI flags and man page

Files:
- edit `src/main.c`
- create `docs/yams.1`
- edit `meson.build`
- edit `Makefile`

Check: make test

- [x] Add `getopt_long` parsing in `main()`, which takes no arguments today:
  `--help`, `--version`, `--player NAME`, `--art-mode MODE` (the 24 names in
  `art_modes`), `--interval N`, `--cache-dir PATH`, `--config PATH`, and
  `--log-file PATH`. Error to stderr with a nonzero exit on unknown flags.
- [x] Order precedence: CLI flags override config file values, and config
  file values override defaults.
- [x] Install the man page `yams.1` through `install_data` in `meson.build`
  and the Makefile install paths. Source its key section from the keymap
  table (see the docs feature in v1.3.0). The key section is written
  manually for now; the keymap-table sourcing waits for the v1.3.0 table.
  The meson `install_data` path stays for packagers; the `yams man`
  runtime installer lands in v1.5.0 below.

## v1.5.0

### feat(cli): `yams tldr` installs the page into the local tldr client

Same pattern as `yams man` (adacovex). The page is authored once in
tldr-pages format and embedded in the binary; the installer detects the
local client family and installs into it, and never breaks when the client
or its cache updates: the page is only written when it differs, and an
unknown client falls back to printing the page instead of failing.

Files:
- create `docs/tldr/yams.md`
- create `tools/gen-tldr.py`
- create `include/tldr_page.h`
- edit `src/main.c`
- edit `docs/yams.1`
- edit `meson.build`
- edit `tests/meson.build`

Check: make test

- [ ] Write `docs/tldr/yams.md` in tldr-pages format from the on-disk
  keymap: start, `q` quit, Space play/pause, `h`/`l` prev/next, `j`/`k`
  seek, `+`/`-` interval, `s` set interval, `a` art selector, `p` player
  selector, `r` refresh, `c` clear cache, `?` help. Keep ASCII art and
  backtick commands only; at most 8 examples; page starts `# yams`, one
  `>` description line, no trailing blank lines.
- [ ] Generate `include/tldr_page.h` from the page with `tools/gen-tldr.py`
  (same shape as `tools/gen-man.py`: ASCII-only, `--check` mode, wired into
  `make test` so the embedded page cannot drift from the authored one).
- [ ] Add a `tldr` subcommand: `yams tldr [--check] [--force]`. Detect the
  client: tealdeer via `tldr --show-paths` ("Custom pages dir:"), else the
  base-client cache pages tree (`~/.cache/tldr/pages` or the platform
  equivalent). Unknown or missing client prints the bundled page to stdout
  with a warning instead of failing.
- [ ] Install writes `<pages-dir>/yams.md` only when the installed page
  differs from the bundled one (byte compare first, so client cache updates
  that keep our page intact are no-ops and never trigger a rewrite). A
  later client cache rebuild that drops the page is detected by `--check`
  and repaired by a plain re-run; nothing is registered with the client, so
  an update of the client cannot corrupt anything we own. `--check` exits 0
  when the installed page matches, 1 when missing or stale; `--force`
  rewrites unconditionally.
- [ ] Cover client detection parsing (`--show-paths` output shapes,
  annotation stripping), the differs-only write decision, and the
  no-client fallback in `tests/test_tldr.c` with injected fake client
  output.
- [ ] Document the tealdeer `custom_pages` snippet and the GNU tldr
  `TLDR_PAGES_DIR` alternative in `README.md`, and mention `yams tldr`
  in `docs/yams.1`.

### feat(tools): Version bump and bump-driven regen

Files:
- create `tools/bump-version.py`
- create `tools/versions.py`
- edit `meson.build`
- edit `Makefile`

Check: make test

- [ ] `tools/bump-version.py 1.5.0` rewrites `project(... version : ...)`
  in `meson.build` (the single manifest, the source of truth), regenerates
  `version.h` inputs by touching nothing (meson derives it), scaffolds
  `docs/changelogs/v1.5.0.md` from the previous changelog when absent, and
  updates an existing changelog's version line. Refuse a malformed version;
  print what changed. Keep the logic in `tools/versions.py` (find/set the
  version, version ordering, newest changelog) so the checkers reuse it.
- [ ] Run `tools/check-version-consistency.py` as part of `make test` so a
  bumped manifest with a stale committed `docs/changelogs` scaffold or a
  mismatched binary fails the gate.

### feat(tools): Version consistency gate

Files:
- create `tools/check-version-consistency.py`
- edit `tests/meson.build`

Check: make test

- [ ] Fail when the sources of truth disagree on the version: `meson.build`
  (manifest), `include/version.h.in` derived `version.h` in the build tree,
  and `build/yams --version` when the binary exists (skip when absent, so
  the gate is meaningful in a fresh checkout). Changelogs and dated records
  are never gated: an old version in history is correct.
- [ ] Register the gate in the test suite so `make test` runs it.

### feat(tools): CLI surface parity gate

Files:
- create `tools/check-surface-parity.py`
- edit `tests/meson.build`
- edit `src/main.c`

Check: make test

- [ ] Single source of truth for flags: move the `getopt_long` optstring and
  the long-option table in `src/main.c` into one named `cli_options` table
  in a new `include/cli_options.h`, and build the getopt call, the `--help`
  text, and the man/tldr surfaces from it. The checker parses this table
  (flags, shorthands, whether each takes an argument) as the reference set.
- [ ] Reference surfaces must advertise exactly the option set with no stale
  entries: the `--help` usage block literals in `src/main.c`, the man page
  OPTIONS/SYNOPSIS (`docs/yams.1`), and the generated page headers.
- [ ] The tldr page is a deliberate cheat-sheet subset: omissions pass,
  stale flags or subcommands fail. `yams` has no subcommands beyond `man`
  and `tldr`; those two must appear in every reference surface.
- [ ] Fail with one line per drift and a summary; exit 1 on any drift, 0
  otherwise. Register in `tests/meson.build` so `make test` runs it.

### chore(build): Migrate Makefile to a shim over Python tasks

Extracts the inline recipes so the runner logic is cross-platform and
`just` can become the primary runner later without breaking `make`.

Files:
- create `tools/tasks.py`
- edit `Makefile`

Check: make test

- [ ] Move each Makefile recipe's logic into `tools/tasks.py` tasks
  (`build`, `test`, `clean`, `release`, `install`, `uninstall`,
  `bump-version`, plus the new gates). Keep every task a plain function
  returning an exit code; no GNU-only shell constructs in Python.
- [ ] Rewrite the `Makefile` as a thin compatibility shim: one line per
  target calling `python3 tools/tasks.py <task>`, keeping every existing
  target name, environment variable (`PREFIX`, `VERSION`), and the `help`
  listing behaviour. CI, docs, and muscle memory keep working.
- [ ] The Makefile gains a target only when the task exists in
  `tools/tasks.py`, so the two front ends never drift.

### docs: Ship the v1.5.0 changelog

Files:
- create `docs/changelogs/v1.5.0.md`

- [ ] Write the changelog entry for v1.5.0 when the version closes, listing
  the features above and the test counts.

Note: `--help` and `--version` landed early in v1.1.0 with minimal text
(direct `argv` checks, `version.h`, unknown-option error). The remaining
flags and the precedence rule above stay in scope for this feature.

### feat(cli): `yams man` installs the page into the local man database

Affects how the man page above is implemented, so it lands in the same
version (adacovex pattern). The man page stops being a meson install-only
artifact and becomes an embedded page the binary can install, check, and
repair at runtime, so a packageless user gets the page without root.

Files:
- create `tools/gen-man.py`
- create `include/man_page.h`
- edit `src/main.c`
- edit `include/debug.h`
- edit `docs/yams.1`
- edit `meson.build`
- edit `tests/meson.build`

Check: make test

- [ ] Author `docs/yams.1` as the single source and generate the C header
  `include/man_page.h` from it with `tools/gen-man.py` (one C string
  constant, ASCII-only, reject non-ASCII; `--check` mode verifies the
  committed header matches the page). Wire the generator into `make test`
  and a meson build target so the header cannot drift.
- [ ] Add a `man` subcommand to the `getopt_long` parser: `yams man
  [--check] [--dir=PATH] [--force]`. Default root: the first home-owned
  `$MANPATH` entry, otherwise `${XDG_DATA_HOME:-~/.local/share}/yams/man`;
  `--dir` overrides.
- [ ] Install: write the embedded page to `<root>/man1/yams.1` (create
  directories, plain write, no shell out), then refresh the man database
  with `mandb` or `makewhatis` when either is on PATH; warn (not fail) when
  neither runs, pointing at `man -l <path>`. When the root is not on the
  man path, print that warning and the `man -l` fallback.
- [ ] `--check` exits 0 when the installed page carries this binary's
  version, 1 when a newer version is needed or none is installed; `--force`
  rewrites even a current page. The page's `.TH` line carries the version so
  `--check` is a parse of the installed page, not a timestamp.
- [ ] Cover the version marker parse, the install path choice (MANPATH entry
  versus data home), and the `--check`/`--force` decisions in a new
  `tests/test_man.c` against a temp root (no mandb needed; the database
  refresh is behind an injection point or skipped when the tool is absent).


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
