# Improv Parser Regression Checks

## Run and Scope

Run `python3 tests/improv/run_tests.py` from the repository root. It needs Python 3 and a C++11 compiler with AddressSanitizer and UndefinedBehaviorSanitizer. The runner compiles the production vendored source directly with small serial, clock and Wi-Fi stubs, and any sanitizer failure ends the test process.

The checks cover every outer payload length byte, exact frame capacity, all 65,536 SSID/password length-byte combinations, missing fields, trailing data, empty/open-network passwords, maximum supported credential lengths, embedded NUL rejection, invalid checksums and every truncated prefix of a credential packet. They also check one-second expiry at the timer boundary and across millisecond rollover, recovery to a valid request, overlapping header bytes, back-to-back installer requests and the newline-before-reply compatibility patch. Unset callback pointers are exercised on stack-allocated library instances.

The tests make no network connections, send no real credentials and leave NVS alone. They do not exercise ESP32 UART buffering, real Wi-Fi connections, browser Web Serial, the captive portal or OTA, so hardware installer tests are still required before release.

---

## Parser Limits and Recovery

The fixed 128-byte receive buffer includes the nine-byte header and the final checksum, so at most 118 payload bytes are accepted. An RPC payload needs at least a command and an inner length. Wi-Fi settings need an SSID of 1–32 bytes and a password of 0–64 bytes, with exact nested lengths and no embedded NULs, because the connection callbacks use C strings. Supported commands without parameters reject extra data; otherwise valid unsupported commands still get the unknown-RPC response.

A partial frame expires after one second in which `handleSerial()` services no further byte; the parser then accepts a fresh header. Noise, an invalid checksum or an oversized length also reset parsing. On an invalid frame only, a checksum byte that matches the next header's initial `I` is kept as a possible header start; a successfully consumed checksum never starts a new partial frame. Without an idle gap, arbitrary payload truncation cannot always be told apart from a continuous byte stream, so when recovering from a truncated transfer, retry after the expiry interval.

The one-second expiry does not fix the existing synchronous Wi-Fi/HTTPS service gaps. Improv's connection wait and scan responsiveness remain Phase 4 work. Packet layout and the supported command shapes follow the [Improv Serial specification](https://www.improv-wifi.com/serial/); this change adds no new commands.
