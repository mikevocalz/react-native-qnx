# Local Debian package for Marathon

Use a trusted, prepared Marathon project with a self-contained JS bundle and no
custom module set. Provide a matching Linux x86-64 or arm64 Marathon host executable.
The target needs compatible Qt, Hermes, JSI and other shared libraries on its system
library path. The package does not bundle these, external assets or Qt plugins.
It is for local development, outside the signed Marathon app format.

```sh
node scripts/package-marathon-deb.mjs "$PROJECT" "$HOST" 1.0.0 notes.deb
dpkg-deb --info notes.deb
dpkg-deb --contents notes.deb
```

The script checks the hashes of the prepared bundle and 128 px icon, copies them
with the host into /usr/lib/rnqnx under the app ID, and uses the Marathon entry
generator for the desktop tile. It refuses to overwrite an existing output.
The package contains no installation hooks. Check library resolution and the host
ABI on the intended machine before use. The local test extracts the package and
checks arguments with an echo fixture. A real Marathon session is still unverified.
