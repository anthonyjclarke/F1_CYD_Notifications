# Administrator Access Host Checks

## Run

Run `python3 tests/admin/run_tests.py` from the repository root. Python 3 and a C++11 compiler with AddressSanitizer/UndefinedBehaviorSanitizer are required. Any sanitizer failure terminates the test process.

The production `admin_access.h` and `admin_web_access.h` headers are compiled directly beside stub Arduino strings, Preferences, hardware RNG and web request classes. Tests cover durable credentials and failures, isolated recovery, BOOT press/release behavior, timer rollover, route access, origin/CSRF decisions, request size/encoding rejection and suppression of screenshot access while credentials are displayed.

---

## Limits

The stubs deliberately do not implement HTTP Digest cryptography, actual AsyncTCP request parsing, ESP32 RNG quality, UART, NVS power-loss behavior, TFT readback or native OTA writes. Library source inspection and a firmware build validate the integration shape; actual provisioning, browser login, screenshot suppression and physical BOOT recovery still require CYD tests. See [Administrator Access](../../docs/ADMIN_ACCESS.md) for the policy and remaining checks.
