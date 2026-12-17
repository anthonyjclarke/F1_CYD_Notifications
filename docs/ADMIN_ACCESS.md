# Web Login and Recovery

## Default: No Login

From 0.11.0 the web login is optional and **off by default**. Every tab of the web UI, firmware updates (`/update`) and the `F1-Display` setup hotspot are open. Nothing is shown on the TFT at boot.

The default password is `Password`. It only matters once login is switched on.

---

## Turning Login On

Open **Settings → Security → Web login**:

1. Tick **Require login**.
2. Optionally enter a new password twice (8–63 plain characters). Leave the fields blank to keep the current password.
3. Click **Save login**.

From then on Settings, System / Diagnostics, screenshots, Telegram actions and firmware updates ask for username `admin` and the password; the browser shows its own sign-in dialog. The Schedule tab stays public. The setup hotspot also uses the password the next time it opens. Untick **Require login** and save to turn it off again.

The change applies straight away, including to ElegantOTA (`setAuth()` / `clearAuth()`), with no restart.

---

## Recovery

Forgotten the password? After the firmware has started, hold BOOT for five seconds until the display says **Release BOOT now**, then release it. Login turns off, the password returns to `Password`, and the device restarts. A button held during start-up is ignored until it is first released. A short press does nothing.

<img src="../images/tft/16_reset_web_login.png" width="320" alt="Reset web login screen">

Recovery removes only the `auth` key in the `f1-admin` NVS namespace. Wi-Fi, `/config.json`, Telegram settings, schedule caches and notification history are kept.

---

## Storage

NVS namespace `f1-admin`:

| Key        | Value                                     |
|:-----------|:------------------------------------------|
| `auth`     | `true` = login required                   |
| `password` | 8–63 printable ASCII characters           |

A missing `auth` key means first boot, a BOOT reset, or an upgrade from 0.10.0 (which stored a generated 32-character password and no `auth` key). In each case the firmware writes the defaults: login off, `Password`. A 0.10.0 device therefore comes up open after upgrading.

Settings are saved to NVS before they take effect; if saving fails the web UI reports it and nothing changes. If NVS cannot be opened at boot the device runs open with the default password. The password is never returned by web APIs or written to serial logs. After `setup()`, it is read and changed only by web handlers, which all run in the AsyncTCP task.

---

## Request Policy

Public, body-free `GET` routes are `/`, `/favicon.ico`, `/logo.raw`, `/api/info`, `/api/schedule` and `/api/races`. `/api/admin` is the probe used when opening a management tab. `POST /api/access` (`auth=1|0`, optional `password`) changes the login.

`AdminGuardHandler` is registered before every other handler, so it decides at header time, before form bodies or upload chunks are processed. Whether or not login is on, it always:

- rejects a mismatched `Origin`, cross-site Fetch Metadata or a mismatched `Referer` (exact host and port);
- requires same-origin browser evidence, or the `X-F1-Request: 1` header, for state changes, including ElegantOTA's `GET /ota/start`;
- limits declared bodies to 2,048 bytes (management) or 2 MiB (OTA), and rejects transfer-encoded bodies (`411`).

With login on it then requires HTTP Digest authentication. Digest controls access on a trusted LAN; it does not encrypt traffic.

---

## Verification

`python3 tests/admin/run_tests.py` compiles the production `admin_access.h` and `admin_web_access.h` with fatal sanitizers. It covers defaults, the 0.10.0 upgrade, password rules, persistence and storage failures, BOOT reset, button debounce/hold/release, and guard decisions with login off and on. NVS, Digest and the buttons are stubs; browser sign-in, hotspot password and physical BOOT recovery need checking on the CYD.
