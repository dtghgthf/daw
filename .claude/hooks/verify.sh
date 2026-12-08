#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Stop hook: before Claude ends a task, build the debug preset, run all tests and run clang-tidy
# on the C++ files changed since the last successful run. Skipped if no build input changed.
#
# Exit code 2 returns the error to Claude, which then has to fix it. If the checks still fail on
# the next attempt (stop_hook_active), the task may end, but with a warning shown to the user, so
# that an unfixable problem can't trap Claude in a loop.

set -uo pipefail

cd "$CLAUDE_PROJECT_DIR" || exit 1

stop_hook_active=$(jq -r '.stop_hook_active // false' 2>/dev/null || echo false)
build_dir=build/debug
stamp="$build_dir/verify-stamp"
log="$build_dir/verify.log"
clang_tidy=/opt/homebrew/opt/llvm/bin/clang-tidy
inputs=(CMakeLists.txt CMakePresets.json cmake config resources src tests .clang-tidy)

# One "hash  path" line per input file, plus the checked-out submodule commits.
fingerprint() {
    git ls-files -z --cached --others --exclude-standard -- "${inputs[@]}" |
        xargs -0 shasum -a 256 2>/dev/null
    git submodule status
}

# .cpp files whose own content or same-named header changed since the last successful run.
files_for_clang_tidy() {
    local previous=$1 current=$2 path
    comm -13 <(sort <<<"$previous") <(sort <<<"$current") |
        sed -n 's/^[0-9a-f]\{64\}  //p' |
        grep -E '^(src|tests)/.*\.(cpp|h)$' |
        while IFS= read -r path; do
            path="${path%.*}.cpp"
            [[ -f "$path" ]] && echo "$path"
        done |
        sort -u
}

fail() {
    local step=$1
    if [[ "$stop_hook_active" == "true" ]]; then
        jq -n --arg message "Checks still failing after a fix attempt: $step. See $log." \
            '{systemMessage: $message}'
        exit 0
    fi
    {
        echo "$step failed. Last lines of $log:"
        tail -n 60 "$log"
    } >&2
    exit 2
}

current=$(fingerprint)
previous=$(cat "$stamp" 2>/dev/null || true)
[[ "$current" == "$previous" ]] && exit 0

mkdir -p "$build_dir"

if [[ ! -f "$build_dir/build.ninja" ]]; then
    cmake --preset debug >"$log" 2>&1 || fail "Configuring (cmake --preset debug)"
fi

cmake --build --preset debug >"$log" 2>&1 || fail "Build (cmake --build --preset debug)"
ctest --preset debug >"$log" 2>&1 || fail "Tests (ctest --preset debug)"

tidy_files=()
while IFS= read -r file; do
    tidy_files+=("$file")
done < <(files_for_clang_tidy "$previous" "$current")

if ((${#tidy_files[@]} > 0)); then
    "$clang_tidy" -p "$build_dir" --quiet "${tidy_files[@]}" >"$log" 2>&1 ||
        fail "clang-tidy on ${tidy_files[*]}"
fi

echo "$current" >"$stamp"
