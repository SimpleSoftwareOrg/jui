#!/usr/bin/env bash
# .github/ci/guard.sh: fails unless this job runs on a standard GitHub-hosted runner of a public repository, the only kind that is free
# (owner's rule: no cost on Actions). labels.sh refuses any other label before a run; this catches what a label does not show: a
# self-hosted or larger runner (another name, other processors) or a private repository. PRIVATE is github.event.repository.private
# (empty in an event without a repository: not checked then).
set -euo pipefail
bad=""
[ "${RUNNER_ENVIRONMENT:-}" = github-hosted ] || bad="$bad runner environment '${RUNNER_ENVIRONMENT:-}';"
[[ "${RUNNER_NAME:-}" =~ ^GitHub\ Actions\ [0-9]+$ ]] || bad="$bad runner name '${RUNNER_NAME:-}';"
[ "$(nproc)" = 4 ] || bad="$bad $(nproc) processors;"
[ "${PRIVATE:-}" != true ] || bad="$bad private repository;"
[ -z "$bad" ] || { echo "guard: not a standard free hosted runner:$bad" >&2; exit 1; }
# the two kinds of runner differ by half again in speed, so a measured time needs the processor's name
echo "guard: ${RUNNER_NAME}, $(nproc) processors ($(sed -n 's/^model name[[:space:]]*: //p' /proc/cpuinfo | head -1)), ${RUNNER_OS:-} ${RUNNER_ARCH:-}, public repository"
