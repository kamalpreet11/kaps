---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - config/kaps.conf.example
  - lib/kaps/config.*
  - lib/kaps/neterr.c
  - tools/kaps-fetch/**
---

# Connecting Kaps to the platform

How to give the iPod what it needs to reach the platform's servers: its config file, its client certificate, its secret for the agent and its login for the broker. They live only on the iPod, never in this repository.

## What goes on the iPod

Everything sits in `/var/mobile/Library/Kaps/`, owned by `mobile` and readable only by it:

| File | What it is |
| --- | --- |
| `kaps.conf` | The servers Settings → Network checks, how to reach the agent and the broker, and the paths to the client certificate. Start from `config/kaps.conf.example` in this repository |
| `mqtt/kaps-ipod.pem` | The iPod's client certificate, from the platform's MQTT CA |
| `mqtt/kaps-ipod.key` | Its private key |
| `services/<id>/` | Each core service's saved state. Kaps creates these itself |

`kaps.conf` is `key = value` lines, and `#` starts a comment. Each `check.<name>.url` adds a server to Settings → Network, with a name under 32 characters. `check.<name>.cert` and `check.<name>.key` give it a client certificate, with paths relative to `/var/mobile/Library/Kaps/` unless they start with `/`. If a key appears twice, the later line wins. Open-Meteo is built in and always checked first, so it isn't in the file, and Settings → Network shows at most 8 servers in all. Kaps reads the file again each time it checks, so no restart is needed after a change.

## Issue the certificate and copy it over

The platform's broker refuses any device without a certificate from its CA. On the Mac, in `kamal-app-platform/`:

```bash
bin/mqtt-ca issue kaps-ipod
```

Then copy the certificate, its key and your config to the iPod and lock the folder down:

```bash
ssh kaps-ipod 'mkdir -p /var/mobile/Library/Kaps/mqtt'
```

```bash
scp -O ~/.config/platform-mqtt-ca/clients/kaps-ipod/kaps-ipod.pem ~/.config/platform-mqtt-ca/clients/kaps-ipod/kaps-ipod.key kaps-ipod:/var/mobile/Library/Kaps/mqtt/
```

```bash
scp -O kaps.conf kaps-ipod:/var/mobile/Library/Kaps/
```

```bash
ssh kaps-ipod 'cd /var/mobile/Library/Kaps && chown -R mobile:mobile . && chmod 700 . mqtt && chmod 600 kaps.conf mqtt/*'
```

The certificate lasts three years. `bin/mqtt-ca list` in the platform repository shows when it expires.

## Let the iPod talk to the agent

The [chat](chatting-with-the-agent.md) uses the same certificate, plus a secret that belongs to this iPod alone. On the VPS, in the platform repository:

```bash
n8n/kaps/device.sh add kaps-ipod Europe/Paris
```

Use your own time zone; the agent goes by it for "today" and "tomorrow". The command prints the secret once. Put it in `kaps.conf` with the agent's address:

```
agent.url = https://agent.<domain>/webhook/kaps
agent.secret = <secret>
agent.cert = mqtt/kaps-ipod.pem
agent.key = mqtt/kaps-ipod.key
```

Running `add` again makes a new secret and the old one stops working. `n8n/kaps/device.sh remove kaps-ipod` shuts the iPod out at once.

## Let the iPod summon you

[Summoning](summoning.md) goes through the platform's MQTT broker. The certificate is the same one, and the login is the iPod's own: user `kaps-ipod`, with the password in `MQTT_KAPS_IPOD_PASSWORD` in the platform's `mqtt/.env`. Add it to `kaps.conf`:

```
mqtt.url = wss://mqtt.<domain>/
mqtt.user = kaps-ipod
mqtt.password = <password>
mqtt.cert = mqtt/kaps-ipod.pem
mqtt.key = mqtt/kaps-ipod.key
```

Kaps reads the lines when the iPod unlocks.

## Check it

On the iPod, open System → Settings → Network. Every server should show `TLSv1.3` (or `TLSv1.2`) and a time.

Over SSH, `kaps-fetch` makes one request through the same TLS code and prints the result as JSON. It uses the CA bundle inside the installed app:

```bash
ssh kaps-ipod '/var/kaps/bin/kaps-fetch https://api.open-meteo.com/v1/forecast?latitude=0\&longitude=0\&current=temperature_2m'
```

```bash
ssh kaps-ipod 'cd /var/mobile/Library/Kaps && /var/kaps/bin/kaps-fetch --cert mqtt/kaps-ipod.pem --key mqtt/kaps-ipod.key https://mqtt.<domain>/'
```

`"error":"ok"` means the connection worked; any HTTP status counts. Otherwise `error` names what failed and `message` says it in words (the table below lists them all). The rest of the line gives `status`, the TLS version in `tls`, the `cipher`, the time in `ms`, `contentType` and the reply `body`. `kaps-fetch` exits with 0 when the request worked, 1 when it failed, and 2 when the command line is wrong.

It also takes `--timeout MS`, `--method POST`, `--body TEXT` and up to 16 `--header 'Name: value'` options, so it can try a webhook by hand. On the Mac, `build/host/kaps-fetch --ca tools/vendor/cacert-<date>.pem <url>` does the same; without `--ca` it looks for the bundle at the iPod's path and fails with `ca-file`.

## When it goes wrong

Settings → Network shows the message in plain words, and `kaps-fetch` shows the code and the message.

| Code | What it means | What to do |
| --- | --- | --- |
| `bad-url` | The address isn't a valid `https://` URL | Fix the `check.<name>.url` line |
| `dns` | The server's name couldn't be looked up | Check the iPod is on Wi-Fi and the host name is right |
| `connect` | Nothing answered at that address | Check the server is up and the port is right |
| `timeout` | The server took too long | Try again; check the iPod's Wi-Fi signal |
| `tls-version` | The server offers nothing newer than TLS 1.1 | The server needs TLS 1.2 or 1.3 |
| `handshake` | The secure connection couldn't be set up | Check the server's TLS setup with `kaps-fetch` on the Mac |
| `cert-untrusted` | The server's certificate isn't from a CA in Kaps's bundle | Use a certificate from a public CA |
| `cert-hostname` | The certificate is for a different name | Check the host name in the URL |
| `cert-expired` | The certificate has expired or isn't valid yet | Renew it on the server |
| `clock` | A certificate's dates failed and the iPod's date is before December 2026 | Set the date in iOS Settings → General → Date & Time |
| `client-cert-required` | The server asked for a certificate and the check didn't send one | Add `cert` and `key` lines for it |
| `client-cert-files` | The paths in `kaps.conf` don't point at readable files, or only one of the two is set | Check the paths and the permissions on `mqtt/` |
| `ca-file` | The CA bundle is missing: the app was installed without `cacert.pem`, or `kaps-fetch`'s `--ca` path is wrong or missing | Run `make install` again, or fix `--ca` |
| `io` | The connection broke part-way | Try again |
| `bad-reply` | The server's reply couldn't be read as HTTP | Check what the server sends with `kaps-fetch` |
| `too-large` | The reply was over the size limit (1 MB by default) | The endpoint is returning more than Kaps expects |
| `no-memory` | The iPod ran out of memory | Restart Kaps |
