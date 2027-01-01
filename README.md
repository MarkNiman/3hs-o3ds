# 3hs O3DS · download buffering experiment

Can the existing 3hs installer spend less time allocating and copying data on the Old Nintendo 3DS LL / XL? This independent project targets the public **3hs 1.6.2** source release. No speedup has been measured on a console yet.

[Review the code changes](https://github.com/MarkNiman/3hs-o3ds/compare/upstream%2F1.6.2...o3ds%2Foptimization) · [Standalone patch](patches/3hs-1.6.2-o3ds-pipeline.patch) · [Test procedure](docs/testing.md) · [Network benchmark](benchmarks/README.md)

## How it works

The original implementation already receives data and writes through the 3DS Application Manager (AM) on separate threads. The proposed change lets them reuse four 128 KiB slots. While one slot receives a block, the writer can process up to three others in order. This removes one heap allocation and payload copy per block in the handoff. A full queue waits on an event.

The patch also checks short writes, final byte counts and resumed HTTPC byte ranges. The existing API authentication, proxy configuration and build files remain in place. The performance trade-offs are described in [architecture](docs/architecture.md).

## Review branches

| Branch | Contents |
| --- | --- |
| `upstream/1.6.2` | Reference source snapshot with the omissions listed below |
| `o3ds/optimization` | Reference plus the eight-file review patch and its tests |
| `main` | Patched tree, review notes, host and ARM checks, network benchmark and observations |
| `o3ds/direct` | Separate experimental client for direct HTTPS testing, outside the review diff |

The primary comparison is the first two branches. This is an internal review in a contributor repository. The upstream team accepts patches via Discord or email as described in its [original README](README.upstream).

## Local checks

On a Linux host with Bash, Python 3.9+, a C compiler and a C++17 compiler, run the following from the root of `main`.

```sh
git apply --reverse --check patches/3hs-1.6.2-o3ds-pipeline.patch
bash tests/o3ds.sh
bash benchmarks/test-host.sh
```

With devkitPro 3ds-dev and DEVKITPRO configured, run the following in a disposable checkout.

```sh
bash ci/arm.sh httpc
bash ci/arm.sh curl
make -C benchmarks
```

The ARM checks compile object files with placeholder service URLs. The benchmark builds independently. Full linking and testing of the service client require the maintainers' build environment. Keep credentials out of this repository and its logs.

## Source and license

Source from the [3hs project](https://hshop.erista.me/3hs), copyright the hShop developer team. The 1.6.2 source archive has SHA-256 `74d374c05093e8eaad440786a76bf69687e73814d04ccf53a3f998a651194f90`. This source snapshot omits `cia_stuff/audio.cwav`, `cia_stuff/banner.bnr` and `romfs/seeddb.bin`. These files are unnecessary for the review. The archive is the reference for the original release.

See the [GPL license](LICENSE), source headers and bundled third-party notices. The modifications are available under GPL-3.0-or-later. This project is independent of hShop.
