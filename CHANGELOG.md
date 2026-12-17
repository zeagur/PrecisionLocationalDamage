# Changes

## 3.1.0 test build

- Recognized creature hits now inherit baseline regional damage and spell conditions automatically.
- Added the Detected anatomy page for reviewing melee contacts and saving race-specific corrections in profiles.
- Preserved exact addon rules and left unknown parts unchanged. Coverage depends on the collision data Precision reports.

## 3.0.0 test build

- The main package includes the original Humanoid ESP and a fallback configuration with six debuffs. The separate framework-only package keeps existing loadouts in control.
- Baseline spells skip blocked hits and nodes already owned by addons. Neck bleeding requires a bladed power attack in the new baseline.

- Pinned CommonLib with legacy and V5 Address Library support. One Windows x64 build targets SE and AE. VR is disabled.
- Added optional in-game configuration, live profiles and a built-in humanoid preset.
- Preserved damage across later spell-only rules. Explicit 1.0 still resets damage.
- Added dodge spell suppression, optional blocked-hit suppression, target filters, weapon switches and armor overrides.
- Guarded missing Precision, unresolved forms, invalid contacts, uninitialized settings and unarmed keyword bypasses.
- Indexed exact body nodes, removed per-hit rule copies and added automated checks. No automatic deployment.

## 2.0.1
- Guarded invalid rigid-body names during combat.

## 2.0.0
- Migrated the original plugin to CommonLib NG and fixed unintended zero damage.
