#!/usr/bin/env bash
# Put a release together from the finished build/Release: the program with its licence
# texts, the SBOM, and the SHA-256 checksums of both.
#
# Usage: tools/package-release.sh VERSION [output-dir]     (default: build/package)
set -euo pipefail
cd "$(dirname "$0")/.."

version=${1:?"usage: tools/package-release.sh VERSION [output-dir]"}
output=${2:-build/package}
name="grid-monitor-${version}-linux-$(uname -m)"

[[ ! -e ${output} ]] || { echo "error: ${output} already exists" >&2; exit 2; }
work=$(mktemp -d)
trap 'rm -rf "${work}"' EXIT

mkdir -p "${output}" "${work}/${name}"
tools/dependencies.py sbom "${output}/field-device-lab-${version}.cdx.json"
tools/dependencies.py licences "${work}/${name}/third-party-licences"
install -m 755 build/Release/grid-monitor "${work}/${name}/"
install -m 644 LICENSE "${work}/${name}/"

# No build time, user or file order, so that the same files give the same archive.
tar --create --directory "${work}" --sort=name --owner=0 --group=0 --numeric-owner \
    --mode=go+rX,go-w --mtime="@$(git log -1 --format=%ct)" "${name}" |
    gzip --no-name >"${output}/${name}.tar.gz"
(cd "${output}" && sha256sum -- * >"${work}/SHA256SUMS")
install -m 644 "${work}/SHA256SUMS" "${output}/"
cat "${output}/SHA256SUMS"
