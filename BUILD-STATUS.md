# Build status

## Build reproducible

- [x] Initial repository scaffold
- [x] OpenOrbis-based Makefile
- [x] GitHub Actions workflow
- [x] Generated application icon
- [x] First successful PKG build (Actions run #13)
- [x] PKG artifact uploaded as `NEXUS-ROBLOX-PKG`

Run #13: https://github.com/caiooshorts-cell/NEXUS-ROBLOX/actions/runs/46340075713

Artifact: https://github.com/caiooshorts-cell/NEXUS-ROBLOX/actions/runs/46340075713

## Current application limitations

The current PKG is a **build-validation starter**, not yet the finished launcher UI. Its entry point currently writes diagnostic text and waits; it does not draw a TV interface or provide DualShock navigation.

- [ ] Native 1080p TV interface using SceVideoOut
- [ ] DualShock 4 navigation using ScePad
- [ ] Settings and system information screen
- [ ] Firmware / environment detection and compatibility checks
- [ ] Launch integration, only if a compatible Roblox client or supported launch target is available

A successful package build confirms that the toolchain produced an artifact. It does not confirm installation or runtime compatibility on a PS4. Do not claim Roblox gameplay works until a real console test proves it.
