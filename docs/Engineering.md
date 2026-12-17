# Engineering and verification

## Ownership

`main.cpp` initializes once at DataLoaded and resolves forms. The engine owns the forms. Missing Precision v4 disables combat. A failed post-hit registration removes the pre-hit callback. PLD installs no engine hooks or per-frame actor scans.

`Config.cpp` validates addon rules and writes a temporary profile before replacing the active file. `Rules.cpp` compiles an exact-name index referencing immutable rules and bindings. `Menu.cpp` edits a draft and publishes a complete plan atomically. Each callback retains its snapshot. Changes between pre-hit and post-hit may span two plans.

`Combat.cpp` checks eligibility and inspects animation state only for possible spells. The graph lock is released before casting. Precision constructs HitData before DealDamage, so its post-hit record cannot prove health loss. Dodge protection checks IsGhost, bIframeActive together with bInIframe, and SpecialFrames_Invincible markers with numeric Duration on the active graph. Other implementations and timing boundaries require testing.

## Automated checks

- `ctest --preset release` runs core regressions, maps the DLL to inspect exports and compatibility flags, and exercises six pages with a simulated host.
- `build/release/pld_check.exe "<game>/Data"` parses addon rules and compares one million linear and indexed lookups. Game form resolution, animation, casting and rendering are outside this benchmark.
- `build/release/pld_address_check.exe "<game>/Data/SKSE/Plugins"` reads the 1.6.1170 and 1.7.104 databases via CommonLib's test API and resolves one sample ID in each.
- Review compiler warnings and run clang-tidy on Rules.cpp and Config.cpp with the Release compile database.

## Manual release checks

Use a disposable mod-manager profile. Record executable, SKSE, Address Library, Precision and framework versions for each run.

1. Launch through SKSE, confirm log counts and registration. Test without Precision in an isolated profile where no other addon requires it. PLD should remain inactive.
2. Without a menu or external addons verify 23 indexed nodes and six rules in the main package. Check neutral behavior with the framework-only package in a clean profile. With the framework try Balanced, all six pages, Apply, Revert and restart persistence.
3. Enable Humanoid and Wounds. Test head damage, weapon and power conditions, unarmed hits and dual wielding. Mute Humanoid spells and confirm Wounds still works.
4. Compare successful dodges with identical early and late hits using TK Dodge RE and the applicable IFrame Generator. Test behavior variables and annotated clips. No PLD spell should land inside invulnerability. Normal effects should resume immediately afterward.
5. Test block protection, actor exclusions, rated gear, uncovered slots and diagnostics. Check brawls separately.
6. Repeat on each claimed runtime. Prioritize 1.7.104 and 1.6.1170. Verify 1.5.97 and 1.6.640 independently. VR is disabled.

Keep the archive, matching PDB, source and checksums. Database tests and simulated callbacks alone cannot establish gameplay compatibility.
