#!/usr/bin/env bash
# Downloads the JAR of JNA that JnaSmoke.java runs with, from Maven Central or one of its mirrors, checks its SHA-256 and prints the path of the file.
#
# usage: fetch-jna.sh <folder>
# The path that it prints is <folder>/jna-<version>.jar, as the folder was given.
#
# JNA is not in a release of GitHub and no ecosystem of Dependabot reads this file, so the version is fixed by hand. To update: set the version,
# download the JAR and the .sha1 of the release from Maven Central, check one against the other, and write the SHA-256 of the JAR here.
set -euo pipefail

if [ "$#" -ne 1 ]; then
  echo "usage: $0 <folder>" >&2
  exit 2
fi
version=5.19.1
sha256=4fb141dd8ef6b0585ffceea4bc49602fbc6312fa977e2c488794ea3e6aafecae

mkdir -p "$1"
jar=$1/jna-$version.jar
path=net/java/dev/jna/jna/$version/jna-$version.jar

# sha256sum is not on macOS, and shasum is not always on Windows
sha256_of() {
  local sum
  if command -v sha256sum > /dev/null; then
    sum=$(sha256sum "$1" | cut -d ' ' -f 1)
    echo "${sum#\\}"
  else
    shasum -a 256 "$1" | cut -d ' ' -f 1
  fi
}

# Maven Central answers 429 (too many requests) to the runners of CI, which share addresses, and curl --retry waits a few seconds only. So each
# mirror is tried a few times with a longer wait after each failure, then the next one. The file counts only when its SHA-256 is the one above: a
# mirror that answers with something else is a failure like any other, and the one that answers it again is not trusted any more than the first
mirrors=(
  https://repo1.maven.org/maven2
  https://maven-central.storage-download.googleapis.com/maven2
  https://repo.maven.apache.org/maven2
)
attempts=4
for mirror in "${mirrors[@]}"; do
  for attempt in $(seq 1 "$attempts"); do
    if curl -fsSL --retry 2 --retry-delay 3 --connect-timeout 20 --max-time 120 -o "$jar" "$mirror/$path"; then
      actual=$(sha256_of "$jar")
      if [ "$actual" = "$sha256" ]; then
        echo "$jar"
        exit 0
      fi
      echo "jna-$version.jar from $mirror has the SHA-256 $actual, expected $sha256" >&2
    fi
    rm -f "$jar"
    if [ "$attempt" -lt "$attempts" ]; then
      wait=$((attempt * 10))
      echo "$mirror failed (attempt $attempt of $attempts), waiting $wait s" >&2
      sleep "$wait"
    fi
  done
done
echo "could not download jna-$version.jar from any mirror" >&2
exit 1
