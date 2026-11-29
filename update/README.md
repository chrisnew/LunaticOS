# Lunatic Update

Lunatic Update checks a signed catalog for a LunaticOS revision. It reuses matching Wine builds and stages the desktop before switching at login. Old prefixes and builds remain available for rollback.

## Use an existing installation

Install the following packages on Debian 13 amd64.

```sh
sudo apt-get install openssl gcc-mingw-w64-i686 binutils-mingw-w64-i686
bash update/install.sh https://updates.example.org/lunatic catalog-public.pem pilot
```

The setup compiles the Win32 update window if the bridge has no prebuilt copy. Choose **XP Shell (Lunatic Update)** at LightDM. In an installation that uses autologin, set the LightDM user session to `xp-shell-update`. **Lunatic Update** is in the Linux applications of the XP Start menu. The tool can also be run from a terminal.

```sh
python3 ~/.local/libexec/lunatic-update/client.py check
python3 ~/.local/libexec/lunatic-update/client.py prepare
python3 ~/.local/libexec/lunatic-update/client.py status
python3 ~/.local/libexec/lunatic-update/client.py rollback
```

Log out and back in to apply the selection. The new session uses a copy of the current Wine prefix. The updater commits it after the XP taskbar starts, or restores the previous desktop and prefix on failure. Application data written after a successful switch remains in that version's prefix if you roll back. Keep disk space for the prefix copy and the previous Wine build. The updater session targets X11.

The catalog URL and channel are in `~/.config/win4wine/update.json`. Import the signing public key through a trusted route. Catalog traffic uses HTTPS, with numeric loopback HTTP allowed for demonstrations and a local server.

## Build and approve

Point a Jenkins Pipeline job at `update/Jenkinsfile` on a Debian 13 amd64 agent with Docker, the LunaticOS build dependencies and room for the Wine cache. The repository's normal build scripts also run without Jenkins.

```sh
bash update/build.sh /srv/lunatic-update/builds debian13-amd64-v1
```

Keep the build environment identity tied to the compiler, dependencies and CPU baseline. The build store retains Wine keyed by that identity, its pinned source and the patch digest. The setup starts with builds that use the normal LunaticOS runtime dependencies. Update package changes that need additional Debian packages or system configuration through the normal administrator setup before approving the release.

The build emits a JSON manifest and SHA-256-named archives. Publish the two archives referenced in the manifest to a static HTTPS directory. A release approver with a separate Ed25519 signing key updates the catalog in the served directory.

```sh
openssl genpkey -algorithm ED25519 -out catalog-private.pem
openssl pkey -in catalog-private.pem -pubout -out catalog-public.pem
python3 update/catalog.py approve pilot /srv/lunatic-update/builds/COMMIT.json \
    --key catalog-private.pem --output /srv/www/lunatic
python3 update/catalog.py approve stable /srv/lunatic-update/builds/COMMIT.json \
    --key catalog-private.pem --output /srv/www/lunatic
```

Pilot and Stable can point at the same tested artifacts. The signing key stays with the approver. A channel's signed catalog references LunaticOS source, built bridge helpers and Wine. The local XP extraction supplies the desktop's Windows files.

## Recovery

The CLI can queue a rollback from a text console. The regular **XP Shell (Wine, X11)** login remains available for maintenance. If the updater session must be repaired after an interrupted trial, start **XP Shell (Lunatic Update)** again so it can restore the saved selection. Do not delete the old prefix or runtime directories while a version there is active.
