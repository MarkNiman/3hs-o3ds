# 3hs 1.6.2 — experimental CIA download buffering

Target for evaluation — Old Nintendo 3DS LL / XL. The change applies to all models built from this tree. Use a separate test build.

## Apply in a clean 3hs 1.6.2 source tree

Use the original archive or the reference branch for this step. The main branch already contains the change. Place the patch in the parent directory of the extracted source tree. From the root of that tree run

```sh
git apply --check --whitespace=error-all ../3hs-1.6.2-o3ds-pipeline.patch
git apply ../3hs-1.6.2-o3ds-pipeline.patch
bash tests/o3ds.sh
```

The tests require a host C++17 compiler and threads. Use the team's normal release configuration for device testing. Keep API credentials within the team's build environment. To undo just this patch in an otherwise unchanged tree, run

```sh
git apply --reverse --check ../3hs-1.6.2-o3ds-pipeline.patch
git apply --reverse ../3hs-1.6.2-o3ds-pipeline.patch
```

## What to review

- The original downloader already has a separate AM writer. The patch removes the additional allocation, copy and free between HTTP reception and that writer. Four reusable 128 KiB slots share a single 512 KiB allocation. One slot is reserved for reception and up to three await or undergo writing. The curl backend still copies its own callback data into the receive slot.
- A full queue waits on a light event with periodic cancellation checks. Failed downloads drop pending slots. The writer joins before AM finalization. Short writes and mismatched final byte counts fail the install. The log reports bytes written and the number of times the producer encountered a full queue.
- The HTTP client also synchronizes progress and cancellation flags, propagates callback errors and checks the requested byte interval on resumed HTTPC CIA transfers. The strict range check expects a complete remaining interval and a numeric total. Check CDN compatibility. The check does not apply to curl.
- Existing authentication, proxy settings, endpoints and build scripts are unchanged. There is no new service or PC relay.

## Verification and open questions

Applied and reversed against the public 3hs 1.6.2 archive. Native tests passed for slot reuse, byte order, partial blocks, blocked cancellation, writer errors and range parsing. ASan and UBSan passed with leak detection disabled. ARM object compilation passed for both HTTPC and curl with devkitARM GCC 16.1.0. Verification used a separate make target, bundled themes, the bundled nblib and nnc include paths and placeholder URLs.

Full client linking, live service behavior, physical AM writes and throughput remain untested. A contiguous allocation may fail under memory pressure. A smaller queue may absorb fewer SD stalls. The change may have little effect when the network or installation service is limiting throughput.

## Suggested device comparison

1. Use matching release builds with and without the patch, the same console, SD card, access point, backend and a team-approved disposable test package. Keep the starting install state identical. Do not use personal save data.
2. Alternate builds for at least three runs each. Record bytes, elapsed time through successful AM finalization, median KiB/s, retries and queue-full counts. Compare elapsed times over the same interval for each build.
3. Check a partial last block, a multiple of 128 KiB, cancellation, a controlled connection interruption with resume, and write failure. Verify that each successful install launches. Report any error codes without URLs or credentials.

## Source identification

- Original 3hs 1.6.2 source archive SHA-256
  `74d374c05093e8eaad440786a76bf69687e73814d04ccf53a3f998a651194f90`
- Patch SHA-256
  `51128892cbae42b181860f347282a863307b19708b1c1384e478ba1b547c6a4d`

Patch submitted under GPL-3.0-or-later, matching the source headers.
