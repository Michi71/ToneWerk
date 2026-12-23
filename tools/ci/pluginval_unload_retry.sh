#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
# pluginval_unload_retry.sh <pluginval command ...> -- runs pluginval and
# repeats the run (three attempts in all) when pluginval itself crashes while
# it unloads the plugin after all tests have passed.
#
# pluginval 1.0.4 is built with JUCE 8.0.3. On Linux its VST3 host can call an
# event callback of a plugin it has just deleted (fixed in JUCE on 2026-09-03,
# "VST3 Host: Fix an occasional crash when removing callbacks from the message
# loop during shutdown"). It strikes when the plugin has a message waiting at
# that moment; the timer inside AudioProcessorValueTreeState is enough, so no
# plugin can rule it out. About one run in twenty died that way.
#
# Only that case is repeated: the run ended with SIGSEGV, no test failed, and
# every test that was started has finished. A crash inside a test, a failed
# test and every other exit code end the job at once, as before.
set -u

attempts=3
log="$(mktemp)"
trap 'rm -f "$log"' EXIT

# True when the log shows no failure and no test that was started and not
# finished: what is left of a run that died while the plugin was unloaded.
crashed_after_tests() {
    if grep -qE '^!!! Test |FAILED' "$1"; then return 1; fi
    awk '/^Starting tests in: /        { started = 1; open = 1 }
         /^Time taken to run test: /   { open = 0 }
         END                           { exit !(started && !open) }' "$1"
}

attempt=1
while :; do
    "$@" 2>&1 | tee "$log"
    status=${PIPESTATUS[0]}
    if [ "$status" -ne 139 ] || [ "$attempt" -ge "$attempts" ] || ! crashed_after_tests "$log"; then
        exit "$status"
    fi
    echo "::warning title=pluginval crashed while unloading the plugin::Attempt $attempt of $attempts: all tests had passed, then pluginval 1.0.4 crashed (host bug fixed in JUCE on 2026-09-03). Running it again."
    attempt=$((attempt + 1))
done
