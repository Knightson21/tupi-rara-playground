#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-2.22.0}"
ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/release"
WIN_STAGE="${OUT_DIR}/stage-win64"
LIN_STAGE="${OUT_DIR}/stage-linux64"

rm -rf "${WIN_STAGE}" "${LIN_STAGE}"
mkdir -p "${WIN_STAGE}" "${LIN_STAGE}"

# Copy Windows standalone .exe + docs + .itch.toml manifest
cp "${ROOT_DIR}/dist/TupiRaraPlayground.exe" "${WIN_STAGE}/"
cp "${ROOT_DIR}/LICENSE" "${WIN_STAGE}/LICENSE.txt"
cp "${ROOT_DIR}/docs/CARA_BERMAIN.txt" "${WIN_STAGE}/CARA_BERMAIN.txt"
cat > "${WIN_STAGE}/.itch.toml" <<'EOF'
[[actions]]
name = "play"
path = "TupiRaraPlayground.exe"
platform = "windows"
scope = "profile:me"
EOF

# Copy Linux native binary + docs + .itch.toml manifest
cp "${ROOT_DIR}/build/TupiRaraPlayground" "${LIN_STAGE}/"
chmod +x "${LIN_STAGE}/TupiRaraPlayground"
cp "${ROOT_DIR}/LICENSE" "${LIN_STAGE}/LICENSE.txt"
cp "${ROOT_DIR}/docs/CARA_BERMAIN.txt" "${LIN_STAGE}/CARA_BERMAIN.txt"
cat > "${LIN_STAGE}/.itch.toml" <<'EOF'
[[actions]]
name = "play"
path = "TupiRaraPlayground"
platform = "linux"
scope = "profile:me"
EOF

# Build ZIP (Windows - itch.io / Game Jolt standard) & TAR.GZ (Linux)
python3 - "${WIN_STAGE}" "${OUT_DIR}/TupiRaraPlayground-v${VERSION}-Windows-x64.zip" <<'PY'
import os, sys, zipfile
stage, out_zip = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for root, _, files in os.walk(stage):
        for f in sorted(files):
            full = os.path.join(root, f)
            rel = os.path.relpath(full, stage)
            zf.write(full, rel)
print("Created:", out_zip)
PY

tar -czf "${OUT_DIR}/TupiRaraPlayground-v${VERSION}-Linux-x64.tar.gz" -C "${LIN_STAGE}" .
rm -rf "${WIN_STAGE}" "${LIN_STAGE}"

(
    cd "${OUT_DIR}"
    sha256sum \
        "TupiRaraPlayground-v${VERSION}-Windows-x64.zip" \
        "TupiRaraPlayground-v${VERSION}-Linux-x64.tar.gz" \
        > SHA256SUMS.txt
)
ls -lh "${OUT_DIR}"/TupiRaraPlayground-v"${VERSION}"-* "${OUT_DIR}/SHA256SUMS.txt"
