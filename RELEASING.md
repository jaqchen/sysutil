# Releasing `sysutil`

This guide is for the maintainer of
[`jaqchen/sysutil`](https://github.com/jaqchen/sysutil). It covers the first
GitHub release and the corresponding LuaRocks package. The release version
for this guide is **1.0.2** (rockspec revision `1.0.2-0`, tag `v1.0.2`).

The official instructions behind these steps are:

- GitHub, managing releases:
  <https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository>
- GitHub CLI `gh release create`:
  <https://cli.github.com/manual/gh_release_create>
- LuaRocks upload documentation:
  <https://github.com/luarocks/luarocks/blob/main/docs/luarocks_upload.md>
- LuaRocks HTTP API (used by `luarocks upload`):
  <https://luarocks.org/docs/api>
- LuaRocks account/login: <https://luarocks.org/login>
- LuaRocks API-key settings (after login): <https://luarocks.org/settings>

## 0. Preflight

Run from the repository root with a clean working tree:

```sh
git status
make clean
make CC=gcc LUA_INCDIR=/usr/include/lua5.1
make tests
```

Optionally repeat the build and test for the other Lua versions you support.
If you changed code or documentation after a release was published, bump
the version and update the rockspec and tag name before repeating this
guide. A packaging-only change can increment the LuaRocks revision
(`1.0.2-1`) without a new source version, but the first release uses
`1.0.2-0`.

Commit every intended source change, including documentation test updates,
and make sure `git status --short` is empty. The release script deliberately
refuses to package a dirty working tree.

## 1. Tag the release

Tag the release commit and push the branch and tag:

```sh
git tag -a v1.0.2 -m "sysutil 1.0.2"
git push origin master
git push origin v1.0.2
```

The tag must be `v1.0.2` because the rockspec's `source.url` points at
`https://github.com/jaqchen/sysutil/archive/refs/tags/v1.0.2.tar.gz`.
Duplicate the procedure with the new version for later releases.

## 2. Create the source tarball and checksum

```sh
make dist
# equivalent: ./scripts/make-release.sh
ls -l dist/sysutil-1.0.2.tar.gz dist/sysutil-1.0.2.tar.gz.sha256
cat dist/sysutil-1.0.2.tar.gz.sha256
```

The script reads the version from `sysutil-1.0.2-0.rockspec`, archives the
tagged commit (or `HEAD` if the tag does not exist yet) with a
`sysutil-1.0.2/` prefix, verifies that the test suite and rockspec are in
the archive, and writes a SHA-256 checksum. The tarball is generated from
git, so untracked files and build artifacts are never included. `dist/` is
ignored by git.

## 3. Publish the GitHub release

### Option A: GitHub web interface

1. Open the repository's **Releases** page and choose **Draft a new
   release**.
2. Select the tag `v1.0.2` (or choose the tag you just pushed).
3. Set the release title to `sysutil 1.0.2`; use the 1.0.2 section of
   [`CHANGELOG.md`](CHANGELOG.md) as the description.
4. Attach these two files from `dist/`:
   - `sysutil-1.0.2.tar.gz`;
   - `sysutil-1.0.2.tar.gz.sha256`.
5. Publish the release. GitHub also offers automatically generated source
   archives; the attached tarball above is the named package artifact.

The GitHub documentation linked above has screenshots and the current menu
names.

### Option B: GitHub CLI

Authenticate once with `gh auth login`, then run:

```sh
gh release create v1.0.2 \
    dist/sysutil-1.0.2.tar.gz \
    dist/sysutil-1.0.2.tar.gz.sha256 \
    --title "sysutil 1.0.2" \
    --notes-file CHANGELOG.md
```

Add `--draft` if you want to inspect the release page before publishing,
then publish it from the web interface. The release uses the existing tag
when one is present, so the tag from step 1 should already be pushed.

Verify that the asset is downloadable and that its checksum matches:

```sh
cd dist
sha256sum -c sysutil-1.0.2.tar.gz.sha256
cd ..
```

## 4. Publish to LuaRocks

The rockspec's `source.url` points at the GitHub tag archive, which is
available once the tag is pushed. The tarball attached to the GitHub
release is the human-facing package; LuaRocks builds its source rock from
the tag archive.

### One-time account setup

1. Sign in or create an account at <https://luarocks.org/login>.
2. Generate an API key on the settings page,
   <https://luarocks.org/settings>. Keep the key out of the repository and
   shell history.
3. Install the LuaRocks command-line tool if it is not already available
   (for example, `sudo apt-get install luarocks` on Debian/Ubuntu).

### Build and upload

First run the local checks:

```sh
luarocks lint sysutil-1.0.2-0.rockspec
luarocks --lua-version=5.1 make sysutil-1.0.2-0.rockspec
```

Then upload (use a temporary key so it is not written to your LuaRocks
configuration):

```sh
printf 'LuaRocks API key: '; read -r -s LUAROCKS_API_KEY; printf '\n'
luarocks upload --temp-key="$LUAROCKS_API_KEY" sysutil-1.0.2-0.rockspec
unset LUAROCKS_API_KEY
```

`luarocks upload` packs `sysutil-1.0.2-0.src.rock` from the rockspec's
source URL and uploads it together with the rockspec. If you already have a
generated source rock, pass it as the second argument:

```sh
luarocks upload --temp-key="$LUAROCKS_API_KEY" \
    sysutil-1.0.2-0.rockspec sysutil-1.0.2-0.src.rock
```

Use `--force` only to correct an upload mistake for the same revision;
otherwise bump the rockspec revision (`1.0.2-1`, and so on).

### Verify the published package

```sh
luarocks search sysutil
luarocks install sysutil
lua5.1 -e 'local s = require "sysutil"; print(s.getpid(), s.uname().sysname)'
```

The module page will be at
`https://luarocks.org/modules/<your-luarocks-user>/sysutil`.

## 5. After publishing

- Check the GitHub release page and download both assets once.
- Run the install command from the README in a clean environment (or a
  temporary LuaRocks tree) and execute a quick `sysutil.call` example.
- If anything has to change, bump the version (for source changes) or the
  LuaRocks revision (for packaging-only changes), update the tag or create
  a new tag, and repeat.
- Do not rewrite an already published tag or LuaRocks version; publish a
  new one instead.
