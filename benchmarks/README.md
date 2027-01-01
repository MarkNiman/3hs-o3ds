# Old 3DS Lab v0.2 · Wi-Fi

This standalone benchmark measures synthetic traffic between a PC and an Old 3DS LL/XL. Use it to establish a LAN baseline. Measuring the effect of the 3hs patch requires separate runs of the original and modified clients on the same hardware. The benchmark has no hShop connection, TLS traffic or installation workload.

## Build and test

Run these commands from `benchmarks/`. Host tests use Python 3.9+, Bash, a C11 compiler and Linux loopback sockets. The console build uses a devkitPro 3ds-dev shell with `DEVKITPRO` set.

```sh
bash test-host.sh
make
```

Copy `build/o3ds-bench.3dsx` to `/3ds/o3ds-bench/o3ds-bench.3dsx` on the SD card. Save a copy of any previous build first.

## Run

1. Use a trusted LAN. The console accepts an unauthenticated peer on TCP and UDP port 34567. Keep that port off the public Internet.
2. Close FTPD, launch the app from Homebrew Launcher and select **Auto Wi-Fi suite**. Press **A** once and keep the lid open.
3. When **Wait** appears, run the following commands in PowerShell on the PC within 90 seconds. Enter the IPv4 address shown on the console. Python uses only the standard library.

```powershell
Set-Location host
$consoleIP = Read-Host "Console IPv4"
py -3 suite.py $consoleIP --baseline 3 --repeats 3 --out ../results
```

The suite starts with three bidirectional reference runs, then varies UDP packet size, rate, receive strategy and buffer settings. **B** cancels the session. Start a new session for each additional command. For a short check, use `py -3 suite.py $consoleIP --quick`. For a single reference run, choose **Network TCP + UDP** and run `py -3 network.py $consoleIP`. Keep **Network + CPU estimate** results separate because the probe can affect timing.

## Read the results

- In `results/reference-*.csv`, `tcp_rx` is throughput from PC to console in bytes per second. Divide by 1024 for KiB/s. Compare medians under matching power, radio and device conditions.
- In `results/suite-*.csv`, compare `goodput_Bps` with `offer_Bps` and `loss_pct`. Check each row's `status` before comparing trials.
- For aggregate JSON metrics, copy the console's `/3ds/o3ds-bench/run-*.json` files into `results/`. From `host/`, run `py -3 summary.py ../results`. This excludes incomplete and cancelled runs. Keep detailed UDP comparisons in the CSV files.

Adapted from Old 3DS Lab v0.2 by the O3DS port team. This edition retains the network modes, host analysis and loopback tests. The console app uses libctru from devkitPro.
