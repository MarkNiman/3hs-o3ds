# Direct HTTPS regression suite

From the fork root, run `python3 -B tests/https/run.py`. On Linux this needs
Python 3.9+, the OpenSSL CLI with `req -addext`, g++ with C++17 (or set `CXX`),
and the libcurl headers and library (7.87+ with TLS support).

The script builds the real `direct/net/net.cc` against host libcurl. Three
loopback-only servers use fresh certificates generated in a temporary folder.
The test process reads its own isolated CA bundle. No keys are committed or
retained and the 3DS RomFS is untouched. All payloads are synthetic. Neither
Internet connectivity nor access to any third-party service is required.

The checks include response sizes, empty bodies, redirects with a body, transfer
cancellation, partial writes, incorrect status codes, failure to begin or write,
downgrade prevention, untrusted certificates, hostname mismatch and invalid
network lifecycle calls. A deliberately unusable HTTPS proxy in the test
environment checks that the direct client does not use proxy settings.

This tests stream handling on a host. It cannot measure 3DS hardware throughput,
the ARM TLS backend, SD installation or service availability.
