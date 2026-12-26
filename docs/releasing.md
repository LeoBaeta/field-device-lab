# Releases

Version 0.1, 2026-12-14. How a release is made, how anyone can verify it, and what happens
when the signing key is lost or stolen. Answers part of T-29 of the
[threat model](security/threat-model.md).

## What each proof shows

| Proof | Shows | Does not show |
|---|---|---|
| `SHA256SUMS` | the file arrived undamaged | who made it: both can be replaced together |
| Signed tag | the maintainer approved this source | what the program was built from |
| Build provenance | GitHub built this file with this repository's workflow, from this commit | that the source is good |

## Verify a release

You need `git`, OpenSSH, and [GitHub CLI](https://cli.github.com/) 2.68 or newer. Start in
a new, empty folder:

```bash
version=v1.1.0
gh release download "${version}" --repo LeoBaeta/field-device-lab

# 1. The files are complete.
sha256sum --check SHA256SUMS

# 2. GitHub built them from this repository, from this tag.
gh attestation verify "grid-monitor-${version}-linux-x86_64.tar.gz" \
    --repo LeoBaeta/field-device-lab \
    --signer-workflow LeoBaeta/field-device-lab/.github/workflows/release.yml \
    --source-ref "refs/tags/${version}"

# 3. The maintainer signed the tag (in a clone of this repository, on main).
git fetch --tags origin
tools/verify-release-tag.sh "${version}"
```

A published release can't be changed, and GitHub signs the list of its files. A recent
GitHub CLI checks that too (tried with 2.107):

```bash
gh release verify "${version}" --repo LeoBaeta/field-device-lab
```

Step 3 trusts the public key in this repository. If that is not enough, compare its
fingerprint with one you recorded earlier or received another way:

```bash
grep -o 'ssh-ed25519 .*' docs/security/allowed_signers | ssh-keygen -lf -
```

`v1.0.0` is older than this process and is not signed.

## Make a release

Only the maintainer does this.

1. `main` is up to date, its checks are green, and the last vulnerability scan is clean.
2. Create the signed tag, check it, and push it:

   ```bash
   git switch main && git pull --ff-only
   git tag -s v1.1.0 -m "grid-monitor v1.1.0: <one line>"
   tools/verify-release-tag.sh v1.1.0
   git push origin v1.1.0
   ```

3. The [release workflow](../.github/workflows/release.yml) verifies the tag, builds and
   tests without any cache, checks the hardening and the dependencies, and prepares a
   **draft** release.
4. Download the files from the draft and follow steps 1 and 2 of "Verify a release".
5. Write the release notes: what changed, security fixes with a link to their
   [advisory](security/vulnerability-handling.md), known limits. Publish.

A published tag or file is never replaced. A mistake is fixed in the next version.

## Release the Yocto SDK

The SDK that cross-compiles the software has its own releases
([ADR 0011](adr/0011-publish-the-sdk-as-a-release.md)), with tags such as `sdk-6.0.5-1`: the
Yocto version and a number. They are never marked as the latest release. The maintainer builds
the SDK; no workflow runs for these tags, and there is no build provenance.

1. `main` is up to date and its checks are green.
2. Build the SDK and prepare the files as in
   [Yocto layers and SDK](../platform/yocto/README.md#prepare-an-sdk-release).
   Build from the `sdk.yml` that the pull request with the new layers proposes.
   That pull request can only be merged after step 5, so the tag names the commit of `main`
   before it. The `sdk.yml` that was really used is in the release, with the source code.
3. Create the signed tag, check it, push it, and upload the files to a draft:

   ```bash
   tag=sdk-6.0.5-1
   git tag -s "${tag}" -m "Yocto SDK 6.0.5, number 1: <one line>"
   tools/verify-release-tag.sh "${tag}"
   git push origin "${tag}"
   gh release create "${tag}" build/sdk-release/* --draft --latest=false --verify-tag \
       --title "Yocto SDK ${tag#sdk-}" --notes-file NOTES
   ```

4. Download the files from the draft into an empty folder and run
   `sha256sum --check SHA256SUMS` there. Install the SDK from them and run `arm64-release`.
   Then publish, still not as the latest release.
5. In the pull request with the new layers, put the tag, the installer's SHA-256 and the hash of
   `sdk.yml` in [`sdk-release.toml`](../platform/yocto/sdk-release.toml), and the version in the
   [dependency register](security/dependencies.toml). `tools/dependencies.py check` names the
   hash of `sdk.yml`. The hash in the repository is what ties the files to the project: the
   signed tag covers a commit, not the files.

The source code stays available for as long as the installer does: remove them only together.

## The signing key

- An SSH key used only to sign in Git, protected by a passphrase, and separate from the key
  that logs in to GitHub. Its public half is in
  [`docs/security/allowed_signers`](security/allowed_signers).
- The private half never leaves the maintainer's machine, except for an encrypted backup
  kept offline. It is never given to CI.
- **Planned replacement:** a pull request adds the new key and gives the old one an end date
  (`valid-before="YYYYMMDD"`), so old releases can still be verified.
- **Lost:** replace it in the same way. Nothing already signed becomes unsafe.
- **Stolen, or perhaps stolen:** remove the key from `allowed_signers` and from GitHub at
  once; an end date is not enough, because the thief chooses the date in a signature. Check
  every tag and release made since it was last certainly safe, and publish a security
  advisory that says which releases to trust. Sign later releases with a new key.

## Limits

- The maintainer's GitHub account can still change the workflow, the key file and the
  repository's rules. An attacker who controls it fails only against someone who compares
  the fingerprint with an independent copy.
- The packaging gives the same archive for the same files, but nobody has checked yet that
  another machine builds the same program.
