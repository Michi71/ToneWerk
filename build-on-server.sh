#!/bin/bash
# Build ToneWerk Standalone on pop-os.local and deploy to this machine.
# Usage: ./build-on-server.sh
set -e
REPO="$(cd "$(dirname "$0")" && pwd)"

echo "==> Syncing source to pop-os.local..."
rsync -az --exclude='Builds/' --exclude='DockerBuilds/' --exclude='.git/' \
    "$REPO/" jerome@pop-os.local:~/projects/ToneWerk/

echo "==> Building on pop-os.local (aarch64 Docker, no LTO)..."
ssh jerome@pop-os.local 'cd ~/projects/ToneWerk && bash build-arm64.sh'

echo "==> Deploying binary to Pi..."
rsync -az jerome@pop-os.local:~/projects/ToneWerk/DockerBuilds/ToneWerk_artefacts/Release/Standalone/ \
    "$REPO/Builds/ToneWerk_artefacts/Release/Standalone/"

echo "==> Done: $REPO/Builds/ToneWerk_artefacts/Release/Standalone/ToneWerk"
ls -lh "$REPO/Builds/ToneWerk_artefacts/Release/Standalone/ToneWerk"
