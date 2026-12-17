# Configuration for addon authors

Place `*_PLD.yaml` files directly under Data. The suffix and node names are case-sensitive. Files load in filename order, then rules in list order. PLD never rewrites these files.

```yaml
- nodeNames: ["NPC Head [Head]", "NPC Neck [Neck]"]
  damageMult: 1.1

- nodeNames: "NPC Head [Head]"
  spell: "Example.esp|0x800"
  weaponKeywords: ["Skyrim.esm|0x1E714", "Skyrim.esm|0x6D930"]
  spellOnlyCriticalHits: false
  spellOnlyPowerAttacks: true
```

Replace the example spell before use. Every rule needs nonempty `nodeNames` and at least one of `damageMult` or `spell`. Names and keywords accept scalars or lists. Form references use plugin filename, vertical bar and a local ID in decimal or 0x-prefixed hexadecimal. Light-plugin IDs must fit 12 bits.

Malformed entries are skipped individually. Broken YAML syntax skips the file. Missing or wrong-type spell or keyword records disable that effect while preserving valid explicit damage.

| Decision | Behavior |
| --- | --- |
| Multiple damage rules | Last explicit multiplier wins. Missing values leave prior damage alone. Explicit zero works. Addon range 0–1000 |
| Multiple spells | All eligible rules run. Repeated node names within a single rule count once |
| Weapon keywords | At least one must match. Unarmed fails a keyword restriction |
| Power and critical | Both are required when both flags are true. Missing flags default to false |
| Target groups | Player, engine player teammates and other NPCs. Some follower systems classify actors differently |
| Overrides | Armor override takes priority over base override, then addon damage, then 1×. Multiply by target scale |
| Profiles | Region values 0–10×, target scales 0–5×. Scale applies only to indexed nodes |
| Spell filters | Source, weapon, region, target and attack filters control spells. Block protection checks Precision's blocked flags |

## Main package defaults

The optional file `SKSE/Plugins/PrecisionLocationalDamage/Baseline.yaml` loads after top-level rules. Every node named in a valid addon rule suppresses the baseline spell on that node, even when the addon is muted. Explicit damage always wins, including zero. A missing multiplier receives baseline damage for the node. Two separate addons can still intentionally stack their own spells. The original Humanoid ESP supplies all six baseline spells. Disabling it disables those effects while retaining damage rules.

## Balanced and armor mapping

| Region | Base | Rated gear slots |
| --- | ---: | --- |
| Head | 1.10× | Head or hair |
| Neck | 1.10× | Body |
| Torso | 1.00× | Body |
| Arms | 0.90× | Hands or forearms |
| Legs | 0.90× | Feet or calves |
| Tail | 0.85× | Tail |

Armor overrides are opt-in. PLD checks the third-person biped slot for an item with positive base armor rating. Coverage is approximate for custom outfits. Other nodes require an addon. Balanced adds no spells and leaves addon spell rules enabled.
