# Ownership of each download buffer

The producer receives into a free slot and publishes its length and cumulative offset. The sole consumer calls FSFILE_Write on the published slot. It advances the read position only after the call completes successfully. A slot cannot be overwritten while AM owns it. The consumer counts bytes written separately from bytes received.

Four 128 KiB slots require one contiguous 512 KiB allocation before an existing installation can be modified. At most three slots are queued or being written. The previous queue could hold eight copied chunks, so a long storage stall can cause the new producer to wait sooner. A fragmented heap may also prevent allocation. The producer records queue-full encounters for device tests.

A failed download discards pending work. An in-flight write may finish. The writer joins before the installer decides whether to finish or cancel the AM transaction. The curl backend still copies bytes from libcurl into the current receive slot. The HTTPC backend checks the Content-Range interval on a resumed transfer against the prior size and offset.

For experimental results, compare completed installations under the same conditions. See [measurement notes](performance.md) and [device checks](testing.md).
