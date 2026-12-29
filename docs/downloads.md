# Downloads

Each release, from 0.21.0 on, has `sg` built for Linux, macOS and Windows, and the explorer, on
[the releases page](https://github.com/smollerGraph/smollerGraph/releases/latest):

| File | For |
|---|---|
| `smollergraph-0.24.0-linux-x86_64.tar.gz` | Linux on Intel and AMD processors: Ubuntu 22.04, Debian 12, Fedora 41, Rocky Linux 9, Amazon Linux 2023 or newer |
| `smollergraph-0.24.0-linux-aarch64.tar.gz` | Linux on Arm processors, the same systems |
| `smollergraph-0.24.0-macos-universal.zip` | macOS 13 or newer, on Apple's processors or Intel's |
| `smollergraph-0.24.0-windows-x64.zip` | Windows 10 or 11, 64-bit |
| `smollergraph-0.24.0-web.zip` | The explorer, for any web server to serve |

Each archive of `sg` has the program, the UI's page in `ui` beside it, and the facts in `data`:

```bash
tar xzf smollergraph-0.24.0-linux-x86_64.tar.gz
cd smollergraph-0.24.0-linux-x86_64
./sg load wikidata.sg data/wikidata.txt
./sg serve wikidata.sg 8474
```

On Windows, it's `sg.exe` in the same commands. `sg` isn't signed with an Apple Developer ID, so
macOS won't open a copy downloaded with a browser until you allow it in System Settings, under
Privacy & Security, or `xattr -d com.apple.quarantine sg` takes the download's mark off it.

`SHA256SUMS` has each archive's checksum, and GitHub's attestation says which workflow built it,
from which commit:

```bash
sha256sum --check --ignore-missing SHA256SUMS     # shasum -a 256 on macOS
gh attestation verify smollergraph-<version>-linux-x86_64.tar.gz --repo smollerGraph/smollerGraph
```

The attestations start with the first release after 0.24.0. The repository moved to the smollerGraph organization after
that one, and GitHub no longer finds the attestations made before the move, for which `gh attestation verify` answers
with a 404. The checksums of those releases still hold.

A version's tag, pushed here, makes the release: `.github/workflows/release.yml` builds each
archive on GitHub's runner for its system, runs the tests there, and uploads them with their
checksums. The Linux and web archives build in Docker too, as `docker build --target linux-package
--output dist .` and `--target web-package`.

## With Docker

`ghcr.io/nenuadrian/smollergraph` is a container image for Intel, AMD and Arm processors, with the same `sg` as the
Linux archives. The mammals and birds from Wikidata are already loaded in it, with their embeddings, and it serves
them on port 8474 when it starts.

```bash
docker run --rm -p 8474:8474 ghcr.io/nenuadrian/smollergraph     # then open http://localhost:8474
```

The image runs the other commands of `sg` too, in its `/graphs` folder, which is where a folder with your facts is
mounted.

```bash
docker run --rm -v "$PWD:/graphs" ghcr.io/nenuadrian/smollergraph load animals.sg animals.txt
docker run --rm -v "$PWD:/graphs" ghcr.io/nenuadrian/smollergraph query animals.sg \
  "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name"
docker run --rm -v "$PWD:/graphs" -p 8474:8474 ghcr.io/nenuadrian/smollergraph serve animals.sg 8474 0.0.0.0
```

`sg` runs as user 1000 in the container, and on a Linux machine where your user has another id, `--user "$(id -u)"`
lets it write to the folder.

| Tag | What it is |
|---|---|
| `latest` | The newest commit of `main` that passed the tests |
| `0.24.0` and later versions | The image of that release |

`.github/workflows/image.yml` builds the Dockerfile's `image` stage on a runner for each processor, runs the tests,
then starts the container and asks it a query before it publishes the image. GitHub's attestation covers the image as
it does the archives.

```bash
gh attestation verify oci://ghcr.io/nenuadrian/smollergraph:latest --repo smollerGraph/smollerGraph
```
