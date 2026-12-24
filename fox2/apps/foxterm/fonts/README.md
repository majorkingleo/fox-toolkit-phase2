# FoxTerm bundled fonts

These fonts are stored for the optional LCARS-inspired FoxTerm skin. The
LCARS header title uses Antonio; the other fonts are available for future skin
and terminal choices. All font files are unmodified upstream downloads. Each
font directory carries the upstream license and copyright notice.

| Directory | Font | Files | License | Upstream |
| --- | --- | --- | --- | --- |
| `Antonio/` | Antonio | `Antonio[wght].ttf` | SIL Open Font License 1.1 (`OFL.txt`) | https://github.com/google/fonts/tree/main/ofl/antonio |
| `Oswald/` | Oswald | `Oswald[wght].ttf` | SIL Open Font License 1.1 (`OFL.txt`), `FONTLOG.txt` | https://github.com/google/fonts/tree/main/ofl/oswald |
| `BarlowCondensed/` | Barlow Condensed | `BarlowCondensed-Regular.ttf`, `BarlowCondensed-SemiBold.ttf`, `BarlowCondensed-Bold.ttf` | SIL Open Font License 1.1 (`OFL.txt`) | https://github.com/google/fonts/tree/main/ofl/barlowcondensed |
| `SairaCondensed/` | Saira Condensed | `SairaCondensed-Regular.ttf`, `SairaCondensed-SemiBold.ttf`, `SairaCondensed-Bold.ttf` | SIL Open Font License 1.1 (`OFL.txt`), reserved font name "Saira" | https://github.com/google/fonts/tree/main/ofl/sairacondensed |
| `JetBrainsMono/` | JetBrains Mono | `JetBrainsMono[wght].ttf` | SIL Open Font License 1.1 (`OFL.txt`) | https://github.com/google/fonts/tree/main/ofl/jetbrainsmono |
| `FiraCode/` | Fira Code | `FiraCode[wght].ttf` | SIL Open Font License 1.1 (`OFL.txt`) | https://github.com/google/fonts/tree/main/ofl/firacode |
| `Hack/` | Hack | `Hack-Regular.ttf`, `Hack-Italic.ttf`, `Hack-Bold.ttf` | MIT (`LICENSE.md`), plus Bitstream Vera / DejaVu notices in that file | https://github.com/source-foundry/Hack/releases/tag/v3.003 |
| `ShareTechMono/` | Share Tech Mono | `ShareTechMono-Regular.ttf` | SIL Open Font License 1.1 (`OFL.txt`), reserved font name "Share" | https://github.com/google/fonts/tree/main/ofl/sharetechmono |

## Bundling notes

- Keep the `OFL.txt` / `LICENSE.md` files next to the fonts in source and in any
  installed or AppImage payload.
- The font binaries here are unmodified. If a font is modified, follow its
  license terms, including Reserved Font Name restrictions.
- The SIL Open Font License applies to the font software, not to the FoxTerm
  application code. FoxTerm itself remains under its own license.
- "LCARS" and Star Trek visual elements may also involve trademark or design
  rights separate from font copyright. Use these fonts for an LCARS-inspired
  skin without claiming official Star Trek/LCARS affiliation.
- Regular, semibold and bold faces are included for the condensed chrome fonts;
  variable fonts cover the weight axes provided upstream. Only Regular, Italic
  and Bold faces are included for Hack.
