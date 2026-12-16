# Local Administrator Access and Recovery

## Using the Display

The development firmware implements P1.2 administrator access. The schedule page remains public. Opening Settings or System / Diagnostics prompts for username `admin` and a password unique to the device. Direct settings, diagnostics, screenshots, Telegram actions and OTA requests require the same authentication.

On the first boot of this firmware, including an upgrade from an older configuration, the device creates and stores its password. It shows the password locally on the TFT for 20 seconds after boot data loading, then plays the normal startup intro. Join the two displayed password lines without spaces. A short press and release of BOOT shows the password again for 20 seconds. Touch input is not used.

For initial Wi-Fi setup, join `F1-Display` using that same password. The TFT displays it while the captive portal is active. Set Wi-Fi and optionally timezone there; configure Telegram through the authenticated Settings tab after joining the network. Existing saved Telegram credentials are preserved and are not copied into the captive portal. Existing devices with working Wi-Fi do not need to provision again.

---

## Password Recovery

After firmware startup, hold BOOT for five seconds until the display says to release it. Release BOOT to reset the administrator password and restart. The replacement password appears locally after restart. Reboot is deferred until release so BOOT is high when restarting. A button held during initial startup is ignored until first release.

Recovery removes only the `password` key in the `f1-admin` NVS namespace. It does not erase Wi-Fi credentials, `/config.json`, timezone, brightness, Telegram credentials, schedule caches or notification history. No filesystem format or partition change is involved. Close stale browser authentication dialogs/tabs after recovery, then sign in with the new password.

The password is immutable in memory while the server runs. Recovery takes effect through a reboot; it does not replace a string while AsyncTCP or an OTA upload is reading it. If credential storage cannot be opened, written or read back successfully, management HTTP returns `503` instead of enabling unauthenticated access. A generated local-only ephemeral password can still protect the provisioning hotspot, but administrator HTTP stays unavailable until durable storage works. Reset failure is shown locally and logged without a secret.

---

## Access and Request Policy

Public, body-free `GET` routes are `/`, `/favicon.ico`, `/logo.raw`, `/api/info`, `/api/schedule` and `/api/races`. `/api/info` contains firmware version, timezone, formatted device time and NTP sync state only. It does not publish network identifiers, heap details or credentials. `/api/admin` is an authenticated probe used when opening a management tab. All other paths and methods require administrator access.

`AdminGuardHandler` is registered before application and ElegantOTA handlers. Its header-time handler selection rejects unauthorized requests before form bodies or upload chunks reach those handlers. Rejected requests use a trivial handler so bodies are discarded. ElegantOTA additionally receives the administrator credentials through its native `begin()` authentication API, protecting its upload callbacks as well as its final response handler. Ordinary middleware alone is insufficient because this installed server dispatches upload callbacks before its middleware chain.

Protected requests reject a mismatched `Origin`, cross-site/same-site Fetch Metadata, or a mismatched `Referer`. State changes, including ElegantOTA's `GET /ota/start`, additionally require same-origin browser evidence or the explicit `X-F1-Request: 1` header for non-browser clients. Exact origin boundaries are checked, including ports. Native OTA on local HTTP can use its same-origin `Referer` even when the browser omits Fetch Metadata. Cross-origin requests are not granted CORS permission.

Declared request bodies are limited to 2,048 bytes for management actions and 2 MiB for OTA. Transfer-encoded bodies are rejected with `411`, so an unknown-length body cannot bypass the header-time budget. Oversized declared bodies receive `413`. These are body limits; they do not replace the server's own header and transport limits.

Authentication uses the installed server's HTTP Digest challenge and authentication implementation. It controls access on a trusted LAN; it does not encrypt browser traffic. The embedded UI never stores the password in browser local storage. This phase does not enable TLS on the device's web server or repair outbound HTTPS peer verification.

---

## Storage, Entropy and Secret Display

Administrator credentials are separate from `AppConfig`, in NVS under `f1-admin/password`. A 128-bit random value is hex encoded to 32 characters. Wi-Fi RF is enabled before `esp_fill_random()` is called, following the ESP32 hardware entropy requirements in the [ESP-IDF RNG documentation](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/system/random.html). No password is derived from the MAC address, firmware version or shared default.

The password is not returned by web APIs or written to serial logs. WiFiManager debug output is disabled because its verbose paths can print the AP password. The TFT secret screen sets an atomic visibility flag before drawing. Screenshot HTTP routes are blocked while it is visible, and both SD and RAM capture implementations check the flag again before reading TFT pixels. The entire TFT is redrawn before capture is re-enabled. This does not resolve the separate screenshot buffer lifetime finding in P2.2.

Application updates preserve the existing NVS/LittleFS partition layout and `PROJECT_NAME`. A rollback to older firmware still needs qualification; older firmware does not enforce the new access policy even if it preserves the extra NVS namespace. The retained pre-hardening image is still not matched to a known-good running image, so P0.4 remains open.

---

## Verification and Remaining Work

`python3 tests/admin/run_tests.py` compiles the production credential, BOOT-button and early-guard headers with fatal AddressSanitizer/UndefinedBehaviorSanitizer checks. It covers password persistence and failed open/write/readback, isolated recovery, debounce/hold/release and rollover, public/protected paths, wrong credentials, origin checks, native OTA's HTTP Referer path, body limits and the secret-screen HTTP guard. The authentication, NVS and RNG transports are stubs; these tests do not verify ESP32 entropy, native Digest cryptography or physical buttons.

The embedded JavaScript was executed with DOM/fetch stubs to check that the public schedule makes no protected requests, a cancelled sign-in stays public, authenticated settings load and brightness `0` survives loading. This is not a browser/device integration test. Existing display and parser sanitizer suites remain passing. The local build uses 1,439,641 application bytes and 55,180 static RAM bytes, with Preferences `2.0.0` added to the baseline dependency graph. No device was flashed or live test messages sent.

P1.2 remains open until hardware checks confirm upgrade without losing settings, local password display/reveal, protected provisioning, public schedule access, native browser sign-in through mDNS and IP, blocked unauthenticated endpoints/uploads, authenticated application OTA and BOOT recovery with the old password rejected. Check that an SD/button/RAM screenshot request cannot capture the password screen and that automatic display rotation resumes after it closes.

P1.3 still needs Telegram token redaction, blank-field preservation, explicit clear and settings-field validation. The token is currently returned only to authenticated administrators. P1.4 still needs certificate trust and its bootstrap/update strategy. No complete security or release qualification is claimed by this phase.
