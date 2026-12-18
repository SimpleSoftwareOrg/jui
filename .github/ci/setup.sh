#!/usr/bin/env bash
# .github/ci/setup.sh: prepare a GitHub-hosted runner to build JUI, as Simple's CI does. Run from the root of a checkout.
#   - gate/ (the submodule c-rigor-gate) at the commit JUI pins, fetched shallow;
#   - the pinned Buck2 client, from the gate's pre-release tools-buck2-<first 8 hex of the pin>, kept only if its sha256 is
#     gate/tools/buck2.version.
# Writes BUCK2_BIN, BUCK2 and TMPDIR to $GITHUB_ENV.
set -euo pipefail
gate_repo=https://github.com/SimpleSoftwareOrg/c-rigor-gate
submodule="$(git ls-tree HEAD gate | awk '{ print $3 }')"
rm -rf gate && mkdir gate
git -C gate init -q && git -C gate fetch -q --depth 1 "$gate_repo" "$submodule" && git -C gate checkout -q FETCH_HEAD
pin="$(tr -d '[:space:]' < gate/tools/buck2.version)"
bin="$RUNNER_TEMP/buck2"
curl -fsSL --retry 3 --max-time 300 "$gate_repo/releases/download/tools-buck2-${pin:0:8}/buck2-x86_64-linux.zst" | zstd -q -dc > "$bin.part"
have="$(sha256sum < "$bin.part" | cut -c1-64)"
[ "$have" = "$pin" ] || { echo "setup: the Buck2 release unpacks to sha256 $have, not the pin $pin" >&2; rm -f "$bin.part"; exit 1; }
chmod 755 "$bin.part" && mv "$bin.part" "$bin"
echo "setup: gate $submodule, Buck2 sha256 $pin"
{
  echo "BUCK2_BIN=$bin"
  echo "BUCK2=gate/tools/buck2"
  echo "TMPDIR=$RUNNER_TEMP"
} >> "$GITHUB_ENV"
