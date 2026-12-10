# Scry

![Scry asking which phone to open](screenshot.png)

Scry opens the Android phone advertising wireless debugging. When `adb mdns services` lists one `_adb-tls-connect._tcp` service, Scry connects to that address with scrcpy. When several are listed, it asks you to pick.

The phone must already be paired, and wireless debugging has to be on. A legacy `_adb._tcp` advertisement is a different socket, so Scry ignores it. Closing Scry leaves the scrcpy window running.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Open the selected phone, or scan again when none are listed |
| Enter | Open the selected phone |
| 1–9 | Open that phone |
| Up, K | Select the previous phone |
| Down, J | Select the next phone |
| R | Scan again |
| ? | Show the shortcuts |
| Q | Quit |
