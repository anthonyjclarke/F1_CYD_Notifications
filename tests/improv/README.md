# Improv Parser Regression Checks

## Run and Scope

Run `python3 tests/improv/run_tests.py` from the repository root. Python 3 and a C++11 compiler supporting AddressSanitizer and UndefinedBehaviorSanitizer are required. The runner compiles the production vendored source directly with small serial, clock and Wi-Fi stubs. Sanitizer failures terminate the test process.

The checks cover every outer payload length byte, exact frame capacity, all 65,536 SSID/password length-byte combinations, missing fields, trailing data, empty/open-network passwords, maximum supported credential lengths, embedded NUL rejection, invalid checksums and each truncated prefix of a credential packet. They also check one-second expiry at the timer boundary and across millisecond rollover, recovery to a valid request, overlapping header bytes, back-to-back installer requests and the newline-before-reply compatibility patch. Unset callback pointers are exercised on stack-allocated library instances.

These tests make no network connections, send no real credentials and do not alter NVS. They do not exercise ESP32 UART buffering, actual Wi-Fi connections, browser Web Serial, the captive portal or OTA. Hardware installer tests remain required before release.

---

## Parser Limits and Recovery

The fixed 128-byte receive buffer includes the nine-byte header and final checksum, so at most 118 payload bytes are accepted. RPC payloads need at least a command and an inner length. Wi-Fi settings require an SSID of 1–32 bytes and a password of 0–64 bytes, with exact nested lengths and no embedded NULs because connection callbacks use C strings. Parameterless supported commands reject extra data; otherwise valid unsupported commands retain the unknown-RPC response.

A partial frame expires after one second without another byte being serviced by `handleSerial()`. The parser then accepts a fresh header. Noise, an invalid checksum or an oversized length also reset parsing. A checksum matching the next header's initial `I` is retained as a possible header start only on an invalid frame; a successfully consumed checksum never becomes a new partial frame. Arbitrary payload truncation without an idle gap cannot always be distinguished from a continuous byte stream, so retry after the expiry interval when recovering from a truncated transfer.

The one-second expiry does not resolve the existing synchronous Wi-Fi/HTTPS service gaps. Improv's connection wait and scan responsiveness remain Phase 4 work. Packet layout and supported command shapes follow the [Improv Serial specification](https://www.improv-wifi.com/serial/); no new commands are introduced here.
