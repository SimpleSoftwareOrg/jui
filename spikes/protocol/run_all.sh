#!/bin/sh
set -eu

A2UI_URL=https://github.com/a2ui-project/a2ui
A2UI_COMMIT=1dec625a065ee1054d797fc96984462e84e77a51
HERE=$(cd "$(dirname "$0")" && pwd)
CACHE=${JUI_PROTOCOL_CACHE:?set JUI_PROTOCOL_CACHE to a scratch directory for clones and build outputs}
FUZZ_SECONDS=${FUZZ_SECONDS:-0}
FUZZ_WORKERS=${FUZZ_WORKERS:-2}
A2UI_DIR=$CACHE/a2ui
BUILD_DIR=$CACHE/build
MAKE="make -C $HERE BUILD_DIR=$BUILD_DIR A2UI_DIR=$A2UI_DIR"

if [ ! -d "$A2UI_DIR/.git" ]; then
    git clone --quiet "$A2UI_URL" "$A2UI_DIR"
fi
git -C "$A2UI_DIR" fetch --quiet origin "$A2UI_COMMIT" 2>/dev/null || true
git -C "$A2UI_DIR" checkout --quiet "$A2UI_COMMIT"

PYTHON=python3
if ! python3 -I -c "import yaml" 2>/dev/null; then
    PYTHON=$CACHE/venv/bin/python
    if ! "$PYTHON" -I -c "import yaml" 2>/dev/null; then
        uv venv --quiet --allow-existing "$CACHE/venv"
        uv pip install --quiet --python "$PYTHON" pyyaml
    fi
fi

mkdir -p "$BUILD_DIR/messages"
python3 -I "$HERE/tools/gen_messages.py" "$A2UI_DIR/catalogs/basic/v1/examples" "$BUILD_DIR/messages"

$MAKE library bench chunk-test sanitized
echo "== chunk-boundary property test"
"$BUILD_DIR/chunk_test" "$BUILD_DIR"/messages/*.jsonl
echo "== chunk-boundary property test under ASan and UBSan"
"$BUILD_DIR/chunk_test_sanitized" "$BUILD_DIR"/messages/*.jsonl
echo "== throughput and memory"
"$BUILD_DIR/bench" "$BUILD_DIR/messages"
echo "== conformance"
$MAKE conformance PYTHON="$PYTHON"

if [ "$FUZZ_SECONDS" -gt 0 ]; then
    $MAKE fuzz fuzz-tiny
    for target in fuzz_protocol fuzz_protocol_tiny; do
        corpus=$CACHE/fuzz/$target
        mkdir -p "$corpus" "$CACHE/fuzz/artifacts"
        "$PYTHON" -I "$HERE/fuzz/seed_corpus.py" "$A2UI_DIR" "$BUILD_DIR/messages" "$corpus"
        "$BUILD_DIR/$target" -fork="$FUZZ_WORKERS" -max_total_time="$FUZZ_SECONDS" -rss_limit_mb=2048 \
            -max_len=16384 -dict="$HERE/fuzz/a2ui.dict" -artifact_prefix="$CACHE/fuzz/artifacts/$target-" \
            "$corpus" 2>&1 | tail -n 3
    done
fi
