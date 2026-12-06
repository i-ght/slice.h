#!/usr/bin/env bash

EXPECTED="2.1.318 (Claude Code)"
ACTUAL=$(claude --version)

if [[ "$ACTUAL" != *"$EXPECTED"* ]]; then
    echo "Error: Expected Claude Code $EXPECTED, got: $ACTUAL"
    exit 1
fi

echo "Claude Code version OK: $ACTUAL"

DISABLE_AUTOUPDATER=1 CLAUDE_CODE_DISABLE_AGENT_VIEW=1 CLAUDE_CODE_DISABLE_AUTO_MEMORY=1 claude --model claude-opus-5-5 --effort medium
