#!/usr/bin/env bash
# Runs Gradle for GitHub Actions: tries again when a download failed, and shows the real cause of an error in a few lines.
# Usage: scripts/build_apk.sh assembleDebug
set -uo pipefail
cd "$(dirname "$0")/.."
task="$1"
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
network='Could not (GET|HEAD|resolve|download|get resource|transfer)|status code (403|408|429|5[0-9][0-9])|Connection (reset|refused|timed out)|connect timed out|Read timed out|UnknownHostException|SSLHandshake|Remote host terminated|Premature end|Exception in thread "main" java\.(io|net)'
# Mistakes in the code. Trying again does not help there.
code='^e: |error: |FAILED: |CMake Error|Unresolved reference|ld\.lld'

for try in 1 2 3; do
    ./gradlew --no-daemon --console=plain "$task" 2>&1 | tee "$log"
    result="${PIPESTATUS[0]}"
    [[ "$result" == 0 ]] && exit 0
    if [[ "$try" == 3 ]] || grep -qE "$code" "$log" || ! grep -qE "$network" "$log"; then
        break
    fi
    echo "A download failed. Trying again in $((try * ${RETRY_SECONDS:-30})) seconds."
    sleep $((try * ${RETRY_SECONDS:-30}))
done

cause="$({
    grep -E -A3 "$code" "$log" | head -n 40
    sed -n '/^\* What went wrong:/,/^\* Try:/p' "$log" | grep -v '^\* Try:' | head -n 40
} | cut -c1-400)"
[[ -n "$cause" ]] || cause="$(tail -n 30 "$log" | cut -c1-400)"
printf '\n========== WHY IT FAILED ==========\n%s\n===================================\n' "$cause"
if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
    printf '## Why the build failed\n\n```\n%s\n```\n' "$cause" >> "$GITHUB_STEP_SUMMARY"
    # One message on the page of the run. Line breaks have their own sign there.
    text="${cause//'%'/%25}"; text="${text//$'\r'/}"; text="${text//$'\n'/%0A}"
    echo "::error title=Why the build failed::${text:0:3000}"
fi
exit 1
