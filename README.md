# Leonida Stancewerkz™

Native garage customization and independent stance tuning for **Vodka** and **Larp**.

> **Work in progress — v0.1.0 Preview.** Back up your saves and existing mods before installing. Confirmed working on **Vodka 0.9.1**. Stance preview and camera behavior have been tested in Vodka; applying every adjustment and persistence still require validation.

## Video Demonstration

[![Watch the Leonida Stancewerkz video demonstration](https://img.youtube.com/vi/RRUDe2k5MWk/hqdefault.jpg)](https://youtu.be/RRUDe2k5MWk)

## Download

[Official preview release](https://github.com/gluizpessin/Leonida-Stancewerkz/releases/tag/v0.1.0-preview)

- [Download v0.1.0 Preview (.zip)](https://github.com/gluizpessin/Leonida-Stancewerkz/releases/download/v0.1.0-preview/Leonida-Stancewerkz-v0.1.0-preview.zip) — compiled plugins
- [Download resource preparation tools and source](https://github.com/gluizpessin/Leonida-Stancewerkz/archive/refs/tags/v0.1.0-preview.zip)
- [SHA-256 checksum](downloads/SHA256SUMS.txt)

## Benefits

- All-shop access to paint finishes and colors, including 19 finish types.
- Expanded rim styles, tires, suspension kits and wheel kits.
- Cross-shop, model-compatible cosmetic components and liveries.
- Support for previously restricted vehicles when used with AVUR.
- A native **Wheels > Stance** menu, without a separate overlay or additional hotkeys.
- 17 independent stance categories with 449 presets: camber, wheel spacing, rim offset, wheel width, rim diameter, and lift/lowering, including front/rear adjustments where supported.
- Front, rear and whole-vehicle previews using the native garage cameras.
- English names and descriptions for the new stance presets.

The preview includes experimental cross-shop upholstery material availability and free native stance completion. Camber and other adjustments have been verified in preview, but committing and saving all of them has not yet been confirmed. Compatibility filtering remains in place for model-specific parts.

## Known issues

See [Known issues](KNOWN-ISSUES.md) for reported limitations, experimental fixes and compatibility details.

## Compatibility

| Environment | Status |
|---|---|
| Vodka 0.9.1 | Confirmed working; tested on supported build 1.0.2.1 |
| Larp | Targeted; not yet runtime-tested |
| English menus | New labels included |
| Other menu languages | Not yet supported |

Other mods that replace the same garage script or localization tables may conflict. Do not install alongside older versions of these plugins or resource patches.

## How to

1. Close your runtime and back up your saves and existing mods.
2. Install the dependencies listed below.
3. Extract the compiled plugins from the preview ZIP into your runtime's ASI plugin directory. On the tested Vodka setup, this is the plugins directory.
4. Extract the source ZIP to a separate working directory.
5. Open PowerShell in that directory. Generate the local resource patches first using:

   ```powershell
   .\Prepare-Resources.ps1 -GameDirectory "D:\Title" -ModsDirectory "D:\Vodka\mods" -ViceRpf "D:\Tools\vicerpf.exe" -Layer vodka -PrepareOnly
   ```

6. If both resource checks pass, run the same command without `-PrepareOnly` to install the patches. For Larp, use `-Layer larp` and the corresponding mods directory.
7. Launch your runtime, visit a garage and open **Wheels > Stance**.

The resource preparation tool generates patches from your own local installation. Original resources, extracted scripts and third-party binaries are not included.

### Uninstall

Close the runtime, remove the ten ASI files provided in the ZIP, and uninstall the two managed resource packs named **Leonida Stancewerkz - Stance Cameras** and **Leonida Stancewerkz - Stance English Labels** using vicerpf. Restore your backups if necessary.

## Dependencies

### Runtime requirements

| Dependency | Purpose |
|---|---|
| [Vodka](https://github.com/skuza-oss/vodka) or Larp | Runtime and mod environment |
| [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) | Required native plugin API |
| [vicerpf-modloader](https://github.com/0x000NULL/vicerpf-modloader) | Required to load the generated stance resource patches |

### Installation tools

| Dependency | Purpose |
|---|---|
| [vicerpf](https://github.com/0x000NULL/vicerpf) | Local resource preparation and installation |
| Python 3 and PowerShell | Generate and install resource patches; not needed during play |

### Feature-specific and compatibility dependencies

| Dependency | Status |
|---|---|
| [AVUR](https://github.com/Picerus/all-vehicle-unlock-register) | Used for previously restricted vehicle registration and garage access; no direct plugin import |
| [ExtendedShops](https://github.com/iMex6K/ExtendedShops) | Present in the tested stack; independent operation still needs validation |
| Menyoo | Optional; not required by our plugins |

The goal is to make the project self-contained apart from the runtime and native hook. Until isolated tests are complete, the tested configuration includes AVUR and ExtendedShops.

## Build from source

Open an x64 Visual Studio Native Tools command prompt, then run PowerShell:

```powershell
.\Build.ps1 -ViceHookLib "D:\SDK\ViceHook.lib"
```

Requires MSVC with C++17 support and the matching ViceHook SDK import library. Compiled ASIs are written to the build directory. The resource generation and validation tools are located in stance-dev.

## Development

- [Changelog](CHANGELOG.md)
- [Roadmap](ROADMAP.md)
- Report bugs with your runtime, build, vehicle and garage, plus steps to reproduce.

## AI assistance

OpenAI Codex assisted with implementation, reverse-engineering analysis, tests and documentation.

## Contributors

- [@gluizpessin](https://github.com/gluizpessin) — project maintainer and testing.

## License

[MIT](LICENSE). Use, modify, redistribute or build upon the project freely, provided that the copyright and license notice are retained. Third-party dependencies retain their own licenses.
