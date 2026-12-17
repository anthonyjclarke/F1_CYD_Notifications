# Telegram Setup

F1 CYD Notifications sends alerts to Telegram by calling the Bot API `sendMessage` method directly over HTTPS. You need your own bot and the chat ID it should post to. Telegram is optional: the display works without it.

---

## What the Device Sends

- A race-week message
- A reminder one hour before Sprint Qualifying, Sprint, Qualifying and the Race
- The race result once the data is available
- An end-of-season summary, once per season, after the final race's results and standings are loaded
- A "calendar published" message when next year's schedule appears on the sportstimes feed (once per season; folded into the summary if the calendar is already out by then)
- A test message and a resend of the last message, on request from the web UI

The bot only sends. It doesn't read commands or messages from Telegram.

Each message is one HTTPS POST with `parse_mode=Markdown`. If Telegram rejects the Markdown (HTTP 400), the device resends it once as plain text.

---

## 1. Create a Bot

1. In Telegram, open a chat with `@BotFather` and send `/newbot`.
2. Give it a display name, then a username ending in `bot`.
3. BotFather replies with a token like `123456789:AA...`. Keep it somewhere safe.

---

## 2. Find Your Chat ID

The quick way is to message `@userinfobot` or `@myidbot`, which reply with your numeric ID.

Or ask the Bot API: send your new bot `/start` (or any message), open `https://api.telegram.org/bot<YOUR_BOT_TOKEN>/getUpdates` and read `chat.id` from the JSON.

A bot can only message a user or chat that has messaged it first, so send it `/start` either way.

### Group chats

Add the bot to the group, send a message in the group, then use `getUpdates` to find the group's `chat.id` (usually negative) and use that as the chat ID. If the bot doesn't see group messages, check its privacy mode in BotFather.

---

## 3. Configure the Device

Open the web UI at `http://f1.local/` (or `http://<device-ip>/`), go to **Settings**, fill in **Bot token** and **Chat ID**, and click **Save settings**. The Wi-Fi setup portal only asks for Wi-Fi and timezone; Telegram is always set here.

Saving changed credentials sends a confirmation message. Sends run on the device's main loop, so the page shows "Sending Telegram message…" and then whether the confirmation went through.

Telegram counts as enabled when both the token and the chat ID are filled in. They're stored in `/config.json` as `bot` and `chat`, with `tgOn` derived from them.

### Send test

Click **Send test** to send a fresh message with the saved token and chat ID. If you've just changed either field, save first. You should receive:

```text
F1 Display Telegram test

Telegram credentials are configured and this chat can receive messages.
```

### Resend last

**Resend last** resends the last message the device delivered successfully. It's kept in LittleFS at `/telegram_last.txt`, so it survives a reboot. It's handy after replacing credentials, but it can't recreate an event notification that never went out, and if nothing has ever been sent there's nothing to resend.

The web UI uses these endpoints: `GET /api/telegram/status`, `POST /api/telegram/test` and `POST /api/telegram/resend`.

---

## Duplicates and Timing

Each notification goes out once per race. A bitmask is saved to config right after each send and resets only when a later race becomes current. Nothing is sent until NTP has synced, so a stale clock after a reboot can't trigger an earlier race's messages. The end-of-season summary and calendar message are tracked by year.

---

## Troubleshooting

### No messages arrive

Check that the device has internet access, the token and chat ID are correct, both fields are filled in, and you've sent `/start` to the bot (or posted in the group).

### The web UI says "Telegram send failed"

Look for `[Telegram]` lines in the serial log, then recheck the token, the chat ID and the network.

### Nothing after changing the settings

Click **Send test**. If it fails, recheck the token and chat ID and make sure you've messaged the bot. If the test works but an event notification was missed, **Resend last** only helps when that message had already been sent successfully once.

---

## Security

Treat the bot token as a secret and never commit a real token or chat ID to git. If it leaks, revoke it in BotFather and set the new one. While the web login is off, anyone on your network can read the token from the web UI; see [Web login and recovery](docs/ADMIN_ACCESS.md).

---

## References

- Telegram Bot API: https://core.telegram.org/bots/api
- BotFather: https://t.me/BotFather
