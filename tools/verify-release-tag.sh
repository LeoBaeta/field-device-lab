#!/usr/bin/env bash
# Check that a release tag was signed by the maintainer and names a commit of main.
#
# Usage: tools/verify-release-tag.sh v1.2.3          a release of the software
#        tools/verify-release-tag.sh sdk-6.0.5-1     a release of the Yocto SDK
#
# The accepted keys are read from docs/security/allowed_signers on origin/main, not from
# the tagged commit: otherwise anyone could tag a commit that lets their own key in.
#
# Exit status: 0 accepted, 1 refused, 2 the check could not do its work.
set -euo pipefail

signers=docs/security/allowed_signers
tag=${1:-}

refuse() {
    echo "refused: $1" >&2
    exit 1
}

version='[0-9]+\.[0-9]+\.[0-9]+'
[[ ${tag} =~ ^(v${version}|sdk-${version}-[0-9]+)$ ]] ||
    refuse "'${tag}' is not a version such as v1.2.3 or sdk-6.0.5-1"
[[ $(git cat-file -t "refs/tags/${tag}" 2>/dev/null) == tag ]] ||
    refuse "${tag} is not an annotated tag"
# The name inside the signed object: a signed tag can be copied to another name.
[[ $(git cat-file tag "refs/tags/${tag}" | sed -n 's/^tag //p;/^$/q') == "${tag}" ]] ||
    refuse "${tag} was signed under another name"

allowed=$(mktemp)
trap 'rm -f "${allowed}"' EXIT
git show "refs/remotes/origin/main:${signers}" >"${allowed}" ||
    { echo "error: no ${signers} on origin/main" >&2; exit 2; }

git -c gpg.ssh.allowedSignersFile="${allowed}" verify-tag "${tag}" ||
    refuse "${tag} has no valid signature by a key in ${signers}"
git merge-base --is-ancestor "${tag}^{commit}" refs/remotes/origin/main ||
    refuse "${tag} is not on main"
echo "accepted: ${tag}, commit $(git rev-parse "${tag}^{commit}")"
