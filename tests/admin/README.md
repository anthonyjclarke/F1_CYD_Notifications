# Web Login Host Checks

## Run

Run `python3 tests/admin/run_tests.py` from the repository root. Python 3 and a C++11 compiler with AddressSanitizer/UndefinedBehaviorSanitizer are required. Any sanitizer failure terminates the test process.

The production `admin_access.h` and `admin_web_access.h` headers are compiled directly beside stub Arduino strings, Preferences and web request classes. Tests cover the default (login off, `Password`), the 0.10.0 upgrade, password rules, persistence and storage failures, BOOT reset, button debounce/hold/release and timer rollover, and guard decisions with login off and on: public paths, origin/CSRF checks and request size/encoding rejection.

---

## Limits

The stubs deliberately do not implement HTTP Digest cryptography, actual AsyncTCP request parsing, UART, NVS power-loss behavior or native OTA writes. Browser sign-in, the hotspot password and physical BOOT recovery still require CYD tests. See [Web login and recovery](../../docs/ADMIN_ACCESS.md).
