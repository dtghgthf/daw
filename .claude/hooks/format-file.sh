#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# PostToolUse hook: formats a C++ file right after Claude has written or edited it.
# Claude Code passes the tool call as JSON on stdin. Exit code 2 shows the message to Claude.

set -euo pipefail

clang_format=/opt/homebrew/opt/llvm/bin/clang-format
file=$(jq -r '.tool_input.file_path // empty')

case "$file" in
    "$CLAUDE_PROJECT_DIR"/external/* | "$CLAUDE_PROJECT_DIR"/build/*) exit 0 ;;
    "$CLAUDE_PROJECT_DIR"/*.h | "$CLAUDE_PROJECT_DIR"/*.hpp) ;;
    "$CLAUDE_PROJECT_DIR"/*.cpp | "$CLAUDE_PROJECT_DIR"/*.mm) ;;
    *) exit 0 ;;
esac

if [[ ! -x "$clang_format" ]]; then
    echo "clang-format not found at $clang_format, so $file was not formatted" >&2
    exit 2
fi

if ! "$clang_format" -i "$file"; then
    echo "clang-format could not format $file" >&2
    exit 2
fi
