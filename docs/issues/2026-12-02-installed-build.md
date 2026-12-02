# 2026-12-02 installed build offset check

## Build identity

The installed game files were inspected on 2026-12-02. The game build ID was
not independently confirmed.

| Item | Current installed files | Previous SDK reference |
| --- | --- | --- |
| GameAssembly PE TimeDateStamp | `0x6B104BA5` | `0x6B0EC449` |
| GameAssembly PE SizeOfImage | `0x0905F000` | `0x09085000` |
| GameAssembly SHA-256 | `1acc9a95ccc2fc2a5c4d202b41124b612a63e155a61d83201ed4f1458e4bf2d5` | `94c2170240de55f755a3cc6f233c7cd5e11277ef721186ed51b4437fba2f29871` |
| UnityPlayer PE TimeDateStamp | `0x6AF4D650` | `0x6A28669F` |
| UnityPlayer PE SizeOfImage | `0x02470000` | `0x02426000` |
| IL2CPP metadata version | `39` | `39` |

## Confirmed metadata layout

The installed `GameAssembly.dll` and `global-metadata.dat` were statically
dumped and inspected together.

- `Game.Game` now has `BuiltInModel` at `+0xD0`, `GameModel` at `+0xD8`, and
  `PaymentsProcessor` at `+0xE0`. The prior SDK expected `GameModel` at
  `+0xE0`; that root offset was updated.
- `GameModel +0x10` still points to `BattleModel`.
- Checked `BattleModel` fields retain their prior offsets: `BattleEntitiesModel`
  `+0x90`, `CharacterSlotsModel` `+0x248`, `BattleCameraModel` `+0x358`,
  coins/crypto `+0x4A8/+0x4B0`, `WorldEntitiesModel` `+0x518`, and delayed use
  action `+0x610`.
- Checked `BattleCharacterModel` and `PlayerClientModel` fields retain their
  prior SDK offsets, including PBM `+0x260`, center position `+0x298`, knockout
  `+0x2A0`, and recoil/fake spread `+0x2A8/+0x2B0`.
- TypeDef indices changed. The SDK fast-path indices were updated to the values
  from this metadata dump; class identity checks remain required.
- The `GetClassByIndex` accessor signature occurs once in the current
  `GameAssembly.dll`; decoding its RIP-relative reference gives class-table
  slot RVA `0x86B6E50`. The SDK slot was updated to that value.
- The updated reference values supplied for this build were applied:
  - `UnityPlayer.dll +0x2277BB8` -> `GameObjectManager` (used by both root
    lookup and camera tag lookup).
  - `TypeInfo.BattleCameraModel`: `0x8253190`.
  - `TypeInfo.WorldEntitiesModel`: `0x8241CF8`.
  - `TypeInfo.BattleCharacterModel`: `0x8256F50`.
  - `TypeInfo.GameModels`: `0x81D0150`.

## Validation limits

No game process was running during the static audit, so the current layout has
not been live-verified. The class-table RVA is signature-derived from the
current binary, but the loaded runtime table still needs validation. The GOM
RVA above was supplied by the user and is now wired into both code paths;
UnityPlayer's other native function and tag-range RVAs were not re-derived.
The current SDK fingerprint now identifies the installed binaries, but this
does not establish that every older native offset is still valid.
