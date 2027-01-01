# 3hs O3DS and 3hs Direct · Third-party notices

These unofficial Old Nintendo 3DS homebrew builds are distributed under
the [GNU GPL version 3](licenses/GPL-3.0.txt),
without warranty. Individual source files retain their own license notices.
The Homebrew Launcher icon in both builds comes from `cia_stuff/icon.png` in 3hs 1.6.2,
copyright © 2021–2026 hShop developer team. The upstream README also credits
Cremè for artwork.

## 3hs O3DS · `3hs-o3ds.3dsx`

This modified version of 3hs 1.6.2 includes the original client, translations,
themes and RomFS resources. The fork changes download buffering, configuration
and the build process. The following components are specific to this build.

| Component | Origin and terms |
| --- | --- |
| [citro2d](https://github.com/devkitPro/citro2d/tree/v1.7.0) | Copyright © 2017–2018 fincs. [citro2d license](licenses/citro2d.txt) |
| [citro3d](https://github.com/devkitPro/citro3d/tree/v1.7.1) | Copyright © 2014–2018 fincs. [citro3d license](licenses/citro3d.txt) |
| nblib | NB API support from `3rd/nblib/`. [GNU GPL version 3](licenses/nblib.txt) |
| nnc (No Nonsense CTR) | Included in the upstream 3hs source distribution under `3rd/nnc/`. The archive contains the [project GPLv3 license](licenses/GPL-3.0.txt) and no separate license file in that directory. |
| stb_image 2.27 | Copyright © 2017 Sean Barrett. Distributed under the MIT option of the [license in the bundled header](licenses/stb-image.txt) at `3rd/3rd/stb_image.h`. |

## Direct mode in the combined 3hs O3DS build and the optional standalone build

| Component | Origin and terms |
| --- | --- |
| libcurl 8.4.0 | Copyright © 1996–2023 Daniel Stenberg and contributors. [curl license](licenses/curl.txt) |
| zlib 1.3.1 | Copyright © 1995–2024 Jean-loup Gailly and Mark Adler. [zlib license](licenses/zlib.txt) |
| quirc | Copyright © 2010–2012 Daniel Beer and contributors. [ISC license](licenses/quirc.txt). Unmodified decoder sources from [revision 92ebeb5](https://github.com/dlbeer/quirc/tree/92ebeb5430247769c13c7836e6855fd75b75c850/lib) are in `direct/qr/quirc/`. |

### Trust roots in Direct mode

The unmodified [Mozilla CA bundle converted by curl](https://curl.se/docs/caextract.html)
is distributed as PEM under the [Mozilla Public License 2.0](licenses/MPL-2.0.txt).
The certificate data is dated 3 December 2026. The corresponding source form
is `direct/net/romfs/cacert.pem` in the source package and `romfs:/cacert.pem`
in the executable. The PEM header names the source and conversion tool.
`direct/net/CA.md` records the download location and checksum.

## Libraries, runtime and startup code in both builds

Both builds use devkitPro's devkitARM toolchain and Nintendo 3DS portlibs.

* Mbed TLS 2.28.8, copyright The Mbed TLS Contributors, is distributed
  under the Apache License 2.0 option of the [upstream dual license](licenses/mbedtls.txt).
  Both builds link mbedcrypto, mbedtls and mbedx509 for Direct mode.
* [libctru](https://github.com/devkitPro/libctru/tree/v2.7.1) provides the
  platform interface under the [libctru license](licenses/libctru.txt).
* The 3DSX startup code from [devkitarm-crtls v1.2.6](https://github.com/devkitPro/devkitarm-crtls/tree/v1.2.6)
  is covered by the [MPL 2.0](licenses/MPL-2.0.txt). The unmodified
  [assembly source](licenses/3dsx_crt0.s) accompanies this notice.
* [Newlib 4.6.0](https://sourceware.org/newlib/) supplies the C and math
  libraries. Its [component notices](licenses/newlib.txt) cover multiple
  architectures, including code outside this ARM build.
* GCC 16.1.0 supplies runtime support, including libgcc and libstdc++.
  The [GNU GPL version 3](licenses/GPL-3.0.txt) and
  [GCC Runtime Library Exception 3.1](licenses/GCC-RUNTIME.txt) apply as
  specified by the individual runtime files.

## Redistribution

Keep this notice and the entire `licenses/` directory with the executable.
Provide the matching source package and build instructions alongside it.
For new builds, check library versions against the SDK and refresh these
notices if the dependencies change.
