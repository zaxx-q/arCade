#!/usr/bin/env bash
# Rebuilds assets/certs/cacert.pem: the root certificates Mozilla trusts for HTTPS servers, as one PEM file.
#
# Why: an Android app cannot count on a file of trusted certificates it can read (the system keeps them in a folder
# of hashed files that apps may not open), and the TLS library built into the app (mbedTLS, cmake/ArcadeCurl.cmake)
# has no store of its own. So the list ships inside the program like every other asset, and app/net_curl.c hands it
# to libcurl. Without it the online leaderboard could not tell the real server from an impostor, and it would
# refuse to connect rather than connect unchecked.
#
# Source: certdata.txt of a pinned NSS release (nss-dev/nss on GitHub), converted by curl's own mk-ca-bundle.pl
# (taken from the pinned curl release, SHA-256 checked). The same inputs give the same file, byte for byte.
# Licence of the data: MPL-2.0 (THIRD_PARTY_NOTICES.md).
#
#   bash tools/update_ca_bundle.sh [NSS_TAG]     (needs git, perl, curl, sha256sum, and a network)
#
# To update: pick a newer NSS release tag (https://github.com/nss-dev/nss/tags), run this, review the change of
# assets/certs/cacert.pem, and put the tag in THIRD_PARTY_NOTICES.md. A root CA that Mozilla distrusts is removed
# from the list by the next update: do one now and then (and whenever a big CA is in the news).
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
NSS_TAG="${1:-NSS_3_134_RTM}"
OUT="assets/certs/cacert.pem"

# the curl release pinned for the build: its version and checksum are read from cmake/ArcadeCurl.cmake
curl_version="$(sed -n 's/^set(ARCADE_CURL_VERSION "\(.*\)")$/\1/p' cmake/ArcadeCurl.cmake)"
curl_sha256="$(sed -n 's/^set(ARCADE_CURL_SHA256 "\(.*\)")$/\1/p' cmake/ArcadeCurl.cmake)"
[ -n "$curl_version" ] && [ -n "$curl_sha256" ] || { echo "ERROR: cannot read the curl version from cmake/ArcadeCurl.cmake"; exit 1; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

echo "NSS $NSS_TAG: fetching certdata.txt"
git clone -q --depth 1 --filter=blob:none --sparse --branch "$NSS_TAG" https://github.com/nss-dev/nss "$work/nss" 2>/dev/null
git -C "$work/nss" sparse-checkout set lib/ckfw/builtins
cp "$work/nss/lib/ckfw/builtins/certdata.txt" "$work/certdata.txt"
# the bundle's header says "as of" the file's date: make it the date of the release, not of this download
touch -d "@$(git -C "$work/nss" log -1 --format=%ct)" "$work/certdata.txt"

echo "curl $curl_version: fetching mk-ca-bundle.pl"
tag="curl-$(printf '%s' "$curl_version" | tr . _)"
curl -fsSL -o "$work/curl.tar.xz" "https://github.com/curl/curl/releases/download/$tag/curl-$curl_version.tar.xz"
echo "$curl_sha256  $work/curl.tar.xz" | sha256sum -c --quiet - || { echo "ERROR: the curl tarball does not match the pinned SHA-256"; exit 1; }
tar -xJf "$work/curl.tar.xz" -C "$work" "curl-$curl_version/scripts/mk-ca-bundle.pl"

mkdir -p "$(dirname "$OUT")"
(cd "$work" && perl "curl-$curl_version/scripts/mk-ca-bundle.pl" -n -q "$work/cacert.pem")
count="$(grep -c 'BEGIN CERTIFICATE' "$work/cacert.pem")"
[ "$count" -ge 100 ] || { echo "ERROR: only $count certificates came out: something is wrong with the input"; exit 1; }
cp "$work/cacert.pem" "$OUT"
echo "wrote $OUT: $count certificates, NSS $NSS_TAG, sha256 $(sha256sum "$OUT" | cut -d' ' -f1)"
