# FoxTerm LCARS MSIX package

The GitHub Actions `foxterm-lcars-release` workflow packs the Win64 zip produced
by the Fedora MinGW job into a full-trust x64 MSIX on a `windows-latest` runner
using the Windows SDK `MakeAppx.exe`.

Local build on a Windows machine with the Windows SDK installed:

```powershell
./packaging/foxterm-lcars/build-msix.ps1 `
  -Version 1.0.0 `
  -Zip dist/foxterm-lcars-1.0.0-win64.zip
```

The generated package is written to `dist/foxterm-lcars-<version>-x64.msix`.

The MSIX identity defaults to:

- Identity Name: `MartinOberzalek.FOXTermLCARS`
- Publisher: `CN=53CADE00-B6BD-4507-A608-B3AA3D3853D7`
- Publisher Display Name: `Martin Oberzalek`
- Package Family Name: `MartinOberzalek.FOXTermLCARS_t8csbb7q1jm6t`

The identity name and publisher match the app reserved in Microsoft Partner
Center. The package family name is derived from those two values; if Partner
Center reports a different expected family name, update both defaults here and
in `build-msix.ps1`.

If Partner Center assigns a different identity name or publisher distinguished
name, set these repository variables or pass the corresponding script
parameters:

- `FOXTERM_MSIX_IDENTITY`
- `FOXTERM_MSIX_PUBLISHER`
- `-Identity` / `-Publisher`

For Store submission use the exact identity reserved in Partner Center. For
local sideloading the `.msix` must be signed with a trusted code-signing
certificate whose subject matches the manifest publisher.
