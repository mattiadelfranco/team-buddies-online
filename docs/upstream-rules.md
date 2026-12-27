# Rules from the upstream maintainer

This fork sends its work to LostTheCodeInside/team-buddies-revival-pc. The maintainer asked for the rules below
(review of PRs #4-#11, 2026-12-09, and of #7-#23, 2026-12-10). Follow them in every change meant for upstream, and in
the fork too, so that the two stay easy to merge.

## Pull requests
- Small PRs, one thing each: review and testing stay fast.
- Upstream merges in order: #7-#11 first (tested there on Windows, Linux and macOS, digests and online included),
  then the maintainer's host-leave / desync-vote change, then #12-#23. Fix a PR on its own branch and carry the fix
  up the stack with merges (no force-push, no rebase of a pushed branch).
- What upstream does not take: the fork's CI, git hooks and agent files (`AGENTS.md`, `CONTEXT.md`, `CLAUDE.md`,
  `tools/check.sh`, `tools/check_arch.py`). Leave them out of upstream branches.
- `CHANGELOG.md`: one short line per change.
- The level editor stays in its own repository (mattiadelfranco/teambuddies-level-editor). The launcher installs only
  its signed zips (`launcher/editor_key.inc`, `tools/sign_editor.sh`).

## Online
- `tbmatch` (`server/`) is live and every player's client talks to it: ask the maintainer before changing it or its
  messages (`server/tbmatch_proto.h`).
- The server's input referee stays on by default (`online_referee`); the host can turn it off.
- `PROTO` (`runtime/netplay.cpp`): one bump per merged batch of PRs, not one per PR.
- Online stays inside the game as well: a player can start, find a match and pick settings without leaving it. Work on
  the in-game online screens (mouse, sharp text, room and match settings in the menu) is welcome there.

## Formats and files
- A custom level's id names its file in `maps/` (`<id>.tbmap`; from the host `<id>-<hash>.tbmap`, written as `.part`
  first): a-z 0-9 . - _, no dot first or last, never a Windows device name (con, prn, aux, nul, com0-9, lpt0-9, with any
  extension) (`runtime/tbmap.cpp`, `tools/tbmap_pack.py`).
- Pictures in a level: at most 2048 x 2048 each and 16 million pixels together, read from the PNG headers first.
- Input from a file or the network: check the range on the value as read (a double from JSON, say) before the cast to
  an integer type, never after (`whole_in` in `runtime/tbmap.cpp`).
- New look and feel stays off by default: `font=game`, `hud_style`, `hud_scale` as the original. Fonts must have a
  licence that allows shipping them (Pixel Operator, CC0).

## Local servers
- A local HTTP server (the level editor's, `editor_server.py`) binds 127.0.0.1, checks the `Host` header (127.0.0.1 or
  localhost at its port) and the `Origin` when sent, and needs a token made at each start (`TB_EDITOR_TOKEN`) that the
  launcher gives the page once (`?token=`, then an HttpOnly, SameSite=Strict cookie).
