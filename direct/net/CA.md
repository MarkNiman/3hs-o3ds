# Public trust roots

`romfs/cacert.pem` is the unmodified Mozilla CA certificate bundle converted
by curl's mk-ca-bundle.pl and downloaded from https://curl.se/ca/cacert.pem.
The certificate data is dated 2026-12-03. Its SHA-256 digest was checked
against https://curl.se/ca/cacert.pem.sha256 before inclusion.

```text
e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12  cacert.pem
```

The Mozilla Public License 2.0 applies to this bundle. A copy is distributed
in `romfs/MPL-2.0.txt`. The original source and conversion tool are referenced
in the PEM header. Review and refresh the bundle before releasing new builds.
Keep certificate and hostname validation enabled. On the console, verify that
the clock and date are correct before diagnosing a TLS failure.
