# On-device URL scanner

Call `direct::scan_url(out)` after `gfxInitDefault()` with the console on the
top screen. It displays a rear-camera preview on the bottom screen, polls B
while waiting for each frame, and stops after 60 seconds. No images are saved.
A decoded string still needs destination checks and confirmation before use.

Compile `scan.cc` as C++ and the four `quirc/*.c` files as C. Link libctru
and libm. Include `quirc/LICENSE` when packaging the application.

The QR decoder is an unmodified copy of the library sources in
[dlbeer/quirc](https://github.com/dlbeer/quirc/tree/92ebeb5430247769c13c7836e6855fd75b75c850/lib),
copyright Daniel Beer and contributors, under the ISC license.
