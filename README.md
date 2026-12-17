# Precision Locational Damage NG

PLD is a native SKSE plugin for melee contacts reported by [Precision](https://www.nexusmods.com/skyrimspecialedition/mods/72347). Version 3.1.0 is a test build. Use a separate mod-manager profile until you have verified gameplay.

## Installation

1. Install [SKSE](https://skse.silverlock.org/) for your exact game executable, a matching [Address Library](https://www.nexusmods.com/skyrimspecialedition/mods/32444) and a working Precision build with API v4.
2. Install **one** ZIP. For a fresh setup use the main ZIP and enable `PrecisionLocationalDamage.esp`. Damage and temporary debuffs work immediately without a menu or separate addon. For an existing Humanoid setup, use the **framework-only** ZIP and keep the existing ESP and YAML files. In both cases the new DLL must win the conflict.
3. For in-game controls, install [SKSE Menu Framework 3](https://www.nexusmods.com/skyrimspecialedition/mods/120352) and its requirements. Open its control panel and select **Precision Locational Damage**.
4. Leave **Addon defaults** selected for automatic behavior. Framework-only users with no addons can choose **Profiles → Balanced humanoid → Apply changes** for damage alone. Switching to framework-only requires removing the main package's Baseline.yaml. Keep the ESP if a save or addon still uses it.

## Out-of-the-box effects

| Region | Damage | Trigger | Temporary effect |
| --- | ---: | --- | --- |
| Head | 1.10× | Mace or warhammer power attack | Slower magicka and shout recovery for 20 seconds |
| Neck | 1.10× | Bladed power attack | Bleeding for 40 seconds at 3 damage per second |
| Torso | 1.00× | Critical hit | Increased incoming damage for 15 seconds |
| Arms | 0.90× | Power attack | Chance of slower attacks for 15 seconds |
| Legs | 0.90× | Power attack | Chance to stagger a non-player target |
| Tail | 0.85× | Power attack | Reduced movement speed for 10 seconds |

These are the baseline spell settings. The game's conditions and other mods affect actual outcomes. Blocked hits skip baseline spells. Existing addon rules take precedence per node, so Humanoid keeps its own neck trigger. A spell-only addon such as Wounds receives the baseline damage where no explicit multiplier exists, without an extra baseline spell.

Wounds - Some Improvements is optional. PLD casts eligible addon spells. The addon controls injuries and which actors receive them. PLD adds no injury system or save records.

## Automatic creature detection

The main package recognizes body parts as Precision reports melee contacts. A recognized wolf head inherits the head damage multiplier and the same mace or warhammer power-attack requirement for the debuff. Exact addon rules take priority. Unrecognized parts stay neutral.

To correct a hit, open **Detected anatomy**, expand the race, choose **Change region**, then select the region or **Ignore**. Use **Apply changes** to save the correction for that race and collision name. **Reset to automatic** removes the correction after you apply it. The list of observed hits resets when Skyrim closes. Saved corrections remain available.

## Menu

| Page | Controls |
| --- | --- |
| General | Target groups, damage scales, spell switches, dodge and block protection |
| Body regions | Base damage, armored damage and spells for each region |
| Detected anatomy | Review detected parts, correct a region or ignore a contact for one race |
| Weapons | Spell eligibility by weapon category, including unarmed |
| Addons | Silence one file's spells and inspect all loaded rules |
| Profiles | Addon defaults, Balanced preset and three editable slots |
| Diagnostics | Session counters for modifiers, spell casts and protected dodges |

**Apply changes** activates the entire draft across characters. **Revert draft** discards unapplied changes. Saving a slot overwrites that slot. Loading a slot previews it until Apply. Restart Skyrim after changing addon files.

Profile files live under `PrecisionLocationalDamage` in your SKSE log directory. Back up `Active.yaml` and `Profile 1.yaml` through `Profile 3.yaml` before clearing logs. Invalid active settings fall back to addon defaults at startup. Saved settings work without the menu framework.

## Troubleshooting

- **DLL rejected** — Inspect `skse64.log` for the specific plugin. Verify runtime, SKSE, Address Library and Precision versions.
- **Missing menu or no changes** — Check `PrecisionLocationalDamage.log` for registered callbacks, framework exports, active nodes and invalid rules. Try Balanced on an ordinary humanoid melee hit. Projectiles are outside PLD.
- **Overlapping effects** — Humanoid and Wounds can both trigger. Mute an individual source on Addons to keep just its damage.
- **Compacted ESP** — Update local FormIDs in its YAML. PLD cannot infer remapped records.
- **Rollback** — Disable this test package and restore the previous DLL. Keep addon data in place.

## Development

Use x64 developer PowerShell with MSVC supporting C++23, Windows SDK, Ninja, CMake 3.25+ and a bootstrapped vcpkg checkout at the baseline in `vcpkg.json`. Set `VCPKG_ROOT` to that checkout.

```powershell
cmake --preset release
cmake --build --preset release --parallel 6
ctest --preset release
./scripts/package.ps1
```

The script creates main and framework-only ZIPs, source ZIP, symbols and checksums in `build/dist`. Compilation never deploys to Skyrim. Never install the entire build directory. The simulated menu host under `build/release/fixtures` is for automated tests only.

Debug and symbols presets use separate build directories. For standalone core tests, configure a separate build with `-DPLD_PLUGIN=OFF`.

### CLion on Windows

Use an x64 Visual Studio toolchain. If CLion injects an older `.vcpkg-clion` checkout, the project recognizes a bootstrapped vcpkg in `build/vcpkg` checked out at the exact manifest baseline (detached HEAD). This leaves the shared installation alone. To recreate that local checkout when the directory is absent, run from the repository root:

```powershell
$baseline = (Get-Content vcpkg.json -Raw | ConvertFrom-Json).'builtin-baseline'
git init build/vcpkg
git -C build/vcpkg fetch --depth 1 https://github.com/microsoft/vcpkg.git $baseline
git -C build/vcpkg checkout --detach FETCH_HEAD
./build/vcpkg/bootstrap-vcpkg.bat -disableMetrics
```

Reload the CMake project. Keep `build/vcpkg` when cleaning build outputs. Use the Release preset for distribution.

See the [configuration reference](docs/Configuration.md) and [changelog](CHANGELOG.md).

Based on the original PLD work by Onvil and Team Blackout. Maintained by madophine. Thanks to Precision, SKSE, CommonLib, SKSE Menu Framework and IFrame Generator contributors. Keep the dependency notices and corresponding sources available with releases.
