# Build-specific research

Target: Dirt Town 0.2.0 public build 8bc760ee0dcf; Community Loader 4.0.12.

The documented SDK exposes tick/frame, player position, controlled machine and checked HookCall. There is no public grade-stick API in this version. Extended Luau does not expose grade sticks either.

Independent read-only inspection of the local game executable found these candidate references to logging format strings. PE exception-directory entries in the same executable identify the containing runtime-function ranges.

| Event | String RVA | Candidate instruction RVA | Runtime-function RVA range |
|---|---:|---:|---:|
| Stick planted | 0x1E438C0 | 0x11C525B | 0x11C4FD0–0x11C5499 |
| Area sticks cleared | 0x1E439B0 | 0x11C542D | 0x11C4FD0–0x11C5499 |
| Stick leaves height mode | 0x1E43B08 | 0x11C65B9 | 0x11C6540–0x11C6719 |
| Save reads grade sticks | 0x1E3D370 | 0x10E43F4 | 0x10E3150–0x10ED59B |

Executable SHA-256: 9F02CD8C62056B51927AFB3ED1F094F2FFA8D0E5589C74083D604A2231CC906C.

These are not established callable function addresses. In particular, stick planting and clearing are referenced by the same runtime-function range, suggesting a common tool/UI handler rather than an insertion function. A disassembler and a controlled in-game test are needed to identify the actual data structure and operation.

## Controlled experiment

Use a disposable single-player site, preferably with no grading sticks:
1. Enable the loader inspector and take a site-memory snapshot with no sticks.
2. Plant a stick at a known point and set its mark height.
3. Snapshot again. Plant a second stick with a distinct height and snapshot.
4. Change only the second stick's height and snapshot.
5. Remove the second stick and snapshot.
6. Compare stable changes; pointer values may vary across process launches. The site's initial snapshot may contain only a pointer to the container; follow candidates in the inspector. Verify field meanings and actual container bounds before trusting them.

Record game build, site, area, stick ID, position and mark. Compare on a second disposable site. The initial plugin never writes game memory and never calls an unverified game address.

## Initial runtime smoke test

December 27, 2026. Windows x64, Community Loader 4.0.12, Dirt Town 0.2.0 build 8bc760ee0dcf.

- The loader detected the plugin, generated its default settings, and registered the tick callback.
- The player triggered the probe with Ctrl+Alt+G and observed the on-screen response.
- The loader log confirmed the player coordinates (84.828, 7.574, 149.976) and the controlled object (walker).
- No plugin error, fault, or disabled message was reported in this run.

This confirms the basic SDK integration. No grade sticks were read or changed by the probe.
