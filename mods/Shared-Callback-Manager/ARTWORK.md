# Shared Callback Manager artwork

Paths below refer to the provider ZIP's mod folder. The separate loose downloads use icon.svg, icon.png, mod-page-image.svg and mod-page-image.png. The MIT license and artwork/render-art.cjs renderer are supplied inside the provider ZIP; they are not separate loose downloads.

Original artwork for the Shared Callback Manager 0.1.0 release.

- `artwork/icon.svg` is the editable 512 x 512 icon source; `images/icon.png` is its verified export.
- `artwork/hero.svg` is the editable 1280 x 720 mod-page source; `images/page-hero.png` is its verified export.

The mark shows one game-update input passing through a shared hub to compatible mod nodes. Ink, warm ivory and muted gold keep the graphic readable without gradients, glow, photographs or third-party branding. The image illustrates the routing concept; it does not establish runtime behavior, available capacity or performance.

All geometry, layout and copy were authored for this project. No source photograph, stock illustration, existing icon, game asset or third-party logo was used. The artwork sources and exports use the accompanying MIT license. No font file is included or embedded. The SVG requests system Arial, Helvetica or a sans-serif fallback; editable text can render differently on a system with different fonts.

## Developer-only export

The recorded export used existing Node v24.22.1 and Sharp 0.35.5, with librsvg 2.63.2 and Cairo 1.18.6. No renderer or dependency was installed for this work. `artwork/render-art.cjs` is source for maintainers, separate from mod installation. In a fresh artwork working folder with Sharp available, run `node render-art.cjs`. If the module is not discoverable by Node, the `SCM_SHARP_MODULE` environment value can point at the already installed Sharp module. The renderer refuses to overwrite existing PNG exports.

The release asset manifest identifies the distributed files. Maintainer export checks inspected the actual PNGs and 32/64 pixel icon derivatives. These checks establish artwork readability and valid exports, not in-game behavior or public-release approval. In a fresh artwork folder, copy the two SVG files and renderer together before exporting; the packaged PNG copies live under images/.

AI disclosure: AI-assisted tools were used during the development and documentation of this mod.
