# Old Nintendo 3DS LL observations

The [four local trials](../benchmarks/results/old-3ds-ll-lan.csv) were recorded with the earlier network benchmark on one console, with CPU estimation disabled. Each trial ran TCP and UDP phases in sequence. At 200, 300, 500 and 1,000 offered UDP packets per second, the console missed 9, 50, 417 and 2,311 out of 3,072 packets respectively. These are individual runs without replication. They do not establish the cause of any TCP variation.

In a separate stock 3hs session the display showed 556.46 KiB/s at 1.5% progress. This single reading includes a different workload and network path. It cannot predict the result of the buffer change.

No controlled patched-versus-stock install timings are available. Compare median elapsed time through AM finalization with matching package size, backend, SD card, console and Wi-Fi. Record failures separately. See the [procedure](testing.md).
