# Web Login Host Checks

## Run

Run `python3 tests/admin/run_tests.py` from the repository root. It needs Python 3 and a C++11 compiler with AddressSanitizer/UndefinedBehaviorSanitizer. Any sanitizer failure ends the test process.

The production `admin_access.h` and `admin_web_access.h` headers are compiled directly against stub Arduino strings, Preferences and web request classes. The tests cover the default (login off, `Password`), the 0.10.0 upgrade, password rules, persistence and storage failures, BOOT reset, button debounce/hold/release and timer rollover. They also cover guard decisions with login off and on: public paths, origin/CSRF checks, and rejection by request size or encoding.

---

## Limits

The stubs do not implement HTTP Digest cryptography, real AsyncTCP request parsing, UART, NVS power-loss behavior or native OTA writes. Browser sign-in, the hotspot password and physical BOOT recovery still need testing on a CYD. See [Web login and recovery](../../docs/ADMIN_ACCESS.md).
