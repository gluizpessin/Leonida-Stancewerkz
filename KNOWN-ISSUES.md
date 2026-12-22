# Known issues

Applies to v0.1.0 Preview. Please report the runtime, supported build, vehicle, garage and steps to reproduce. Back up saves before testing.

| Issue | Status / limitation |
|---|---|
| Stance adjustments revert after exiting a submenu | Previously reported for camber, spacing, width and rim diameter: preview responds, but the purchase does not commit. The experimental free native completion path is included in this release and has not yet been runtime-validated. |
| Stance save/reload persistence | Not yet verified for all presets or vehicles. |
| Upholstery materials | Cross-shop expansion was incomplete in testing. An experimental correction is included but not yet confirmed. |
| Restricted vehicle access | Uses AVUR in the tested configuration. Some unusual vehicles may still lack valid parts or a compatible native garage route. |
| Model-specific parts and performance upgrades | Some previous broad unlock experiments exposed invalid options or caused crashes. The current preview deliberately retains model compatibility and does not promise unsupported performance or cosmetic parts. |
| Startup and native stance menu availability | The menu depends on successful catalog registration. On a slow or unsupported startup, validation may fail and the stance menu may be absent rather than forcing unsafe changes. |
| Larp support | Targeted but not yet runtime-tested. Vodka on build 1.0.2.1 is the tested environment. |
| Cross-mod conflicts | Other mods that replace the same script, localization or native inventory functions may conflict. ExtendedShops was present in the tested setup; independent operation remains unverified. |
| Languages | New stance text is currently provided only in English. |
| Wheel and tire geometry | Linked width and extreme presets may need further tuning for individual vehicles; geometry and handling limits are model-specific. |

Historical instability in earlier experimental builds is not evidence that the current preview still crashes. Do not force unsupported upgrades if the native menu rejects them.

See the [roadmap](ROADMAP.md) for planned fixes.
