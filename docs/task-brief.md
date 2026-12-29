# Task brief

Fill this in before handing a task to an AI agent (or opening an issue for one). The agent answers with a plan
first and waits; it writes code only after the plan is approved. One task, one branch, one PR to `main`.

```text
Goal: <what must be true at the end, one or two sentences>
Target files: <exact paths, e.g. game/data/custom_levels.cpp, converter/convert_disc.cpp>
Context to read: AGENTS.md, CONTEXT.md, <a real file of the same kind to copy the shape from>
Invariants: <what must not change, e.g. online play between Windows, Linux and macOS stays in step;
             save files; teambuddies.ini keys>
Online: <does it change what the peers compute or send? then PROTO in game/online/netplay.cpp goes up>
Forbidden: <e.g. no new dependencies, no edits under third_party/, no reformatting, no changes to CI>
Validation: sh tools/check.sh full; <with the disc: ./build_mac.sh, then what to play or which TB_ variables>
Output: first the plan, then wait; at the end a diff summary, risks, and the commands run with their output.
```

## Example

```text
Goal: the extra maps on the European disc show their own loading picture instead of Quarry's.
Target files: game/data/custom_levels.cpp
Context to read: AGENTS.md, CONTEXT.md, docs/BUILDING.md, game/data/custom_levels.cpp
Invariants: the game's own maps keep their pictures; online play stays in step.
Online: no (loading pictures are drawn locally).
Forbidden: no files from the disc in the repository; no new dependencies.
Validation: sh tools/check.sh full; on the Mac with the disc: DISC=... ./build_mac.sh, then load each extra map.
Output: plan first; then diff summary, risks, command output.
```
