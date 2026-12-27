#!/bin/sh
#
# Build dist/sysutil-<version>.tar.gz and its SHA-256 checksum from a
# committed git revision. The version is read from sysutil-*.rockspec.
#
# The working tree must be clean so the tarball cannot accidentally contain
# files that are missing from the commit.
#
set -eu

die() {
	echo "make-release: $*" >&2
	exit 1
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$script_dir/.." && pwd)
cd "$root"

command -v git >/dev/null 2>&1 || die "git is required"
git rev-parse --is-inside-work-tree >/dev/null 2>&1 ||
	die "not inside a git working tree"

if [ -n "$(git status --porcelain)" ]; then
	die "working tree is not clean; commit or stash changes first"
fi

set -- sysutil-*.rockspec
if [ ! -f "$1" ]; then
	die "no sysutil-*.rockspec found"
fi
if [ "$#" -ne 1 ]; then
	die "multiple sysutil-*.rockspec files found; keep exactly one"
fi
rockspec=$1

full_version=$(sed -n 's/^version[[:space:]]*=[[:space:]]*"\([^"]*\)".*/\1/p' \
	"$rockspec" | head -n 1)
[ -n "$full_version" ] || die "could not read version from $rockspec"
version=${full_version%-*}
[ -n "$version" ] || die "invalid version '$full_version' in $rockspec"
tag="v$version"

ref=HEAD
if git rev-parse -q --verify "refs/tags/$tag" >/dev/null; then
	tag_commit=$(git rev-parse "$tag^{commit}")
	head_commit=$(git rev-parse HEAD)
	if [ "$tag_commit" != "$head_commit" ]; then
		die "$tag exists but does not point at HEAD; check out the tagged commit"
	fi
	ref=$tag
else
	echo "make-release: warning: tag $tag does not exist yet;" \
		"archiving HEAD" >&2
fi

dist="$root/dist"
mkdir -p "$dist"
archive="sysutil-$version.tar.gz"

git archive --format=tar.gz --prefix="sysutil-$version/" \
	-o "$dist/$archive" "$ref"

tar -tzf "$dist/$archive" | grep -q "^sysutil-$version/tests/test_call.lua$" ||
	die "archive is missing the test suite"
tar -tzf "$dist/$archive" | grep -q "^sysutil-$version/$rockspec$" ||
	die "archive is missing $rockspec"

if command -v sha256sum >/dev/null 2>&1; then
	(cd "$dist" && sha256sum "$archive" > "$archive.sha256")
elif command -v shasum >/dev/null 2>&1; then
	(cd "$dist" && shasum -a 256 "$archive" > "$archive.sha256")
else
	die "neither sha256sum nor shasum is available"
fi

echo "Wrote dist/$archive"
echo "Wrote dist/$archive.sha256"
cat "$dist/$archive.sha256"
