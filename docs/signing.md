# Signing and notarizing the macOS builds

A release builds the macOS bundles (VST3, AU, CLAP and the standalone app),
signs them with a Developer ID under the hardened runtime, has Apple notarize
them and staples the ticket to each bundle, so that Gatekeeper opens them
without a warning. This happens in the workflow's step *Sign and notarize
(macOS)*, with [tools/ci/macos_sign.sh](../tools/ci/macos_sign.sh), on a
tag and on a run started by hand, and only once the secrets below are set.
Without them the bundles keep the ad hoc signature that every macOS build
gets: valid, but not notarized, so users have to allow them once.

The plug-ins run in the host's process, and the standalone app has no audio
input and loads no foreign library, so none of them needs entitlements.

## What is needed

An Apple Developer Program membership, as an individual or an organization.
The team ID needs no secret: it is part of the certificate.

### 1. The Developer ID Application certificate

1. In Xcode: *Settings → Accounts*, choose the Apple ID, *Manage
   Certificates…*, **+**, *Developer ID Application*. Only the account holder
   may create it. (Or on developer.apple.com, *Certificates* → **+** →
   *Developer ID Application*, with a signing request from *Keychain Access →
   Certificate Assistant → Request a Certificate from a Certificate
   Authority*.) If Xcode claims that only the account holder can do this
   although you are, take the way through the website.
   If the keychain then calls the certificate not trusted, Apple's
   intermediate certificate is missing: install
   [DeveloperIDG2CA.cer](https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer),
   and leave the trust settings as they are.
2. In *Keychain Access*, *My Certificates*: right click *Developer ID
   Application: … (TEAMID)* → *Export…* as `.p12`, with a password. The
   export holds the private key; keep it safe, it signs in your name.

### 2. A key for the notary service

In App Store Connect: *Users and Access → Integrations → App Store Connect
API → Team Keys*, **+**, a name, the role *Developer*. Download the `.p8`
file (it can be downloaded only once), and note the *Key ID* and, above the
list, the *Issuer ID*.

### 3. The repository's secrets

| Secret | Value |
|---|---|
| `MACOS_CERTIFICATE_P12` | the `.p12` file in Base64 |
| `MACOS_CERTIFICATE_PASSWORD` | the `.p12` file's password |
| `NOTARY_KEY_P8` | the `.p8` file's text, as it is |
| `NOTARY_KEY_ID` | the key's Key ID |
| `NOTARY_ISSUER_ID` | the Issuer ID |

Set them on GitHub under *Settings → Secrets and variables → Actions*, or
with the GitHub CLI (each command asks for the value or reads the file):

```bash
base64 -i DeveloperID.p12 | gh secret set MACOS_CERTIFICATE_P12
gh secret set MACOS_CERTIFICATE_PASSWORD
gh secret set NOTARY_KEY_P8 < AuthKey_XXXXXXXXXX.p8
gh secret set NOTARY_KEY_ID
gh secret set NOTARY_ISSUER_ID
```

Delete the `.p12` and `.p8` files from places they need not be once the
secrets are set; keep one copy where you keep such things.

## Trying it before a release

Start the workflow by hand: *Actions → Build → Run workflow* on `main`, or
`gh workflow run build.yml --ref main`. The macOS job's step *Sign and
notarize (macOS)* ends with `Signed, notarized and stapled.`; notarizing
takes a few minutes. The zip is among the run's artifacts. Unpacked on a
Mac:

```bash
spctl --assess --type install --verbose=2 "ToneWerk.vst3"
spctl --assess --type execute --verbose=2 "ToneWerk.app"
```

Both say `accepted` and `source=Notarized Developer ID`.

To try the script itself without a certificate, sign a copy of the
artefacts ad hoc: `SIGN_IDENTITY=- tools/ci/macos_sign.sh <folder>`.

## Windows

Windows builds stay unsigned; signing them needs a code signing certificate
of its own (Azure Trusted Signing, or a certificate authority).
