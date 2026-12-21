# Connecting Kaps to the platform

How to give the iPod what it needs to reach the platform's servers: its config file and its MQTT client certificate. Both live only on the iPod, never in this repository.

## What goes on the iPod

Everything sits in `/var/mobile/Library/Kaps/`, owned by `mobile` and readable only by it:

| File | What it is |
| --- | --- |
| `kaps.conf` | The servers Settings → Network checks, and the paths to the client certificate. Start from `config/kaps.conf.example` in this repository |
| `mqtt/kaps-ipod.pem` | The iPod's client certificate, from the platform's MQTT CA |
| `mqtt/kaps-ipod.key` | Its private key |
| `services/<id>/` | Each core service's saved state. Kaps creates these itself |

`kaps.conf` is `key = value` lines, and `#` starts a comment. Each `check.<name>.url` adds a server to Settings → Network. `check.<name>.cert` and `check.<name>.key` give it a client certificate, with paths relative to `/var/mobile/Library/Kaps/` unless they start with `/`.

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

## Check it

On the iPod, open System → Settings → Network. Every server should show `TLSv1.3` (or `TLSv1.2`) and a time.

Over SSH, `kaps-fetch` makes one request through the same TLS code and prints the result as JSON. It uses the CA bundle inside the installed app:

```bash
ssh kaps-ipod '/var/kaps/bin/kaps-fetch https://api.open-meteo.com/v1/forecast?latitude=0\&longitude=0\&current=temperature_2m'
```

```bash
ssh kaps-ipod 'cd /var/mobile/Library/Kaps && /var/kaps/bin/kaps-fetch --cert mqtt/kaps-ipod.pem --key mqtt/kaps-ipod.key https://mqtt.<domain>/'
```

`"error":"ok"` means the connection worked; any HTTP status counts. Otherwise `error` names what failed (`client-cert-required`, `cert-untrusted`, `clock`, `timeout` and so on) and `message` says it in words. On the Mac, `build/host/kaps-fetch --ca tools/vendor/cacert-<date>.pem <url>` does the same.

## When it goes wrong

- **`client-cert-files`.** The paths in `kaps.conf` don't point at readable files, or only one of the two is set.
- **`client-cert-required`.** The server asked for a certificate and the check didn't send one. Add `cert` and `key` lines for it.
- **`clock`.** The iPod's date is before December 2026, so no certificate can be checked. Set the date in iOS Settings.
- **`ca-file`.** The app was installed without `cacert.pem`. Run `make install` again.
