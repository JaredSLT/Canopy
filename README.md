# Canopy

Canopy is a local program for one indoor cannabis room. It keeps the General Hydroponics Flora charts, climate bands, mixes, plants, and the farm log. One computer holds the database. Other computers are terminals and never open that file.

## Start the host

On the computer that keeps the records:

```
canopy --serve
```

The database is `$XDG_DATA_HOME/canopy/canopy.db`, or `~/.local/share/canopy/canopy.db` when `XDG_DATA_HOME` is unset. The first run writes `host.crt` and `host.key` beside it. The host listens on `127.0.0.1` port `8741`.

A room terminal on this same computer does not need `--serve`. `canopy` and `canopy --gui` start the host when the configured address is this machine and nothing is listening. `--gui` opens the window. Without it, Canopy opens the text UI.

## A terminal in another room

On the host computer, add a listen line to `~/.config/canopy/config` (or `$XDG_CONFIG_HOME/canopy/config`):

```
listen=192.168.1.20
port=8741
```

`listen` is the address of this computer on the farm network. Leave it out to stay on this computer only.

On the room terminal:

```
canopy --host 192.168.1.20 --port 8741
```

Add `--gui` for the window. The first connection shows the certificate fingerprint. Accept it only when it is the host you meant to open. Accept writes `~/.config/canopy/client`. A later connection with a different fingerprint is refused and nothing is saved.

If the room terminal cannot reach the host, Canopy says so and does not create a database there.

## Signing in

The first person types a name and a 6-digit PIN twice and becomes the commander. Later sign-ins are the name and the PIN. Five wrong PINs for one name lock that name for 15 minutes, and a restart does not clear the lock.

The screen locks after 5 minutes without a key, click, or touch. Unlock with the same PIN, or choose "Someone else" to sign in as another person. Every visit starts on the room list. The first row is All rooms.

A viewer can look. A grower can log and mix. A commander can also arm devices, manage people, and back up. There is no way to delete a person, and the last commander cannot be demoted.

## Backup

A commander copies the database to `backups/canopy-YYYYMMDD-HHMMSS.sqlite` next to the database. The screen shows the path.

## Home Assistant

Put `base_url`, `token_file`, and `poll_seconds` in the host config when sensors should be read for you. The token file must be mode `0600`. Without that config, type the readings in by hand. The host is the only process that polls. Do not run `canopy-logd` on a timer while `canopy --serve` is running, or the same alert can fire twice. `canopy-logd --once` remains a one-shot poll.

## Build

GTK 4, OpenSSL, SQLite, libcurl, and CDK 5 are required. CMake uses pkg-config for GTK and for CDK when a `cdk` module is installed. Otherwise it uses the `CDK_ROOT` cache path.
