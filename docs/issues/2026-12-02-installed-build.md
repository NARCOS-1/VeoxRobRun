# 2026-12-02 installed build offset check

## Build identity

The installed game files were inspected on 2026-12-02. The game build ID was
not independently confirmed.

| Item | Current installed files | Previous SDK reference |
| --- | --- | --- |
| GameAssembly PE TimeDateStamp | `0x6B107143` | `0x6B0EC449` |
| GameAssembly PE SizeOfImage | `0x09060000` | `0x09085000` |
| GameAssembly SHA-256 | `66b144c2c0010d84bc2343a9f55e66e61db53eae8b986ebf4ce9360cc85ba401` | `94c2170240de55f755a3cc6f233c7cd5e11277ef721186ed51b4437fba2f29871` |
| UnityPlayer PE TimeDateStamp | `0x6AF4D650` | `0x6A28669F` |
| UnityPlayer PE SizeOfImage | `0x02470000` | `0x02426000` |
| IL2CPP metadata version | `39` | `39` |

The installed `GameAssembly.dll` was refreshed again at 3:41 PM on 2026-12-02.
Its SHA-256 is `66b144c2c0010d84bc2343a9f55e66e61db53eae8b986ebf4ce9360cc85ba401`;
the metadata SHA-256 is
`f808ee18dfa1534b05681ef66988a54cc01b4459d0c73944728fb0b914cc8b01`.
`UnityPlayer.dll` remains byte-identical to the preceding snapshot.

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
  slot RVA `0x86B7F50`, moved from `0x86B6E50`. The SDK slot was updated.
- A fresh v39 dump confirms the same TypeDef indices and checked field offsets
  as the preceding 2026-12-02 snapshot. The GOM RVA remains `0x2277BB8`
  because `UnityPlayer.dll` did not change.
- The user supplied `UnityPlayer.dll +0x2277BB8` for `GameObjectManager`; it
  remains current because `UnityPlayer.dll` is unchanged and is used by both
  root lookup and camera tag lookup.
- Current `GameAssembly.dll` `script.json` TypeInfo entries re-derived these
  RVAs from the prior 3:41 PM snapshot:
  - `BattleCameraModel`: `0x8253190` -> `0x82543E0`.
  - `WorldEntitiesModel`: `0x8241CF8` -> `0x8242F48`.
  - `BattleCharacterModel`: `0x8256F50` -> `0x82581A0`.
  - `GameModels`: `0x81D0150` -> `0x81D13A0`.
  The remaining `TypeInfo` constants in `RobRunSDK.h` were also refreshed from
  the same current address table. `TypeInfo.GameModels` is used by inventory
  and world-entity code.

## Validation limits

No game process was running during the static audit, so the current layout has
not been live-verified. The class-table slot was signature-derived; the
TypeInfo RVAs were read from the current `script.json`; runtime pointers still
need validation. The GOM RVA was supplied by the user and remains current
because UnityPlayer did not change. UnityPlayer's other native function and
tag-range RVAs were not re-derived. The SDK fingerprint identifies the
installed binaries, but this does not establish that every native offset is
valid at runtime.
