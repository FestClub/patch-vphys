# patch-vphys

Metamod:Source plugin (32-bit) that guards
`IVP_Impact_Solver_Long_Term::do_impact_of_two_objects` in `vphysics_srv.so`
against the null-pointer SIGSEGV (fault addr 0x24, crash at vphysics_srv.so+0xf8d03).
The unchecked NULL return of `IVP_Friction_System::find_pair_of_cores` is found by
byte signature and guarded at load time.

## Layout
- `src/patch_vphys.cpp` – the plugin
- `third_party/hl2sdk-css` – HL2SDK (`css` branch), fetched by `build.sh`, git-ignored
- `third_party/metamod-source` – Metamod:Source 1.12-dev, fetched by `build.sh`, git-ignored
- `.github/workflows/release.yml` – builds and publishes a release on tag `v*`

## Build
Requires clang with 32-bit support (`-m32`).

```sh
git clone https://github.com/FestClub/patch-vphys.git
./build.sh   # downloads deps into third_party/, outputs dist/addons/ (git-ignored)
```

## Install
Download `patch_vphys-vX.Y.Z.zip` from Releases (or build) and copy `addons/*` into the server's `cstrike/addons/` (needs Metamod:Source loaded).
The plugin is loaded through `addons/metamod/patch_vphys.vdf`.

## Testing
`PVPHYS_TEST=1` simulates a NULL return from `find_pair_of_cores` to exercise the guard.

## Evidence
- crash.limetech.org: 12 crashes, same top function.

## Release
`git tag v1.0.0 && git push origin v1.0.0` – CI builds and attaches the zip.
