#!/usr/bin/env bash
# B0-F002 self-test: task-owned container identity and bounded cleanup.
#
#   ci/test-container-cleanup.sh [image]
#
# Exercises ci/container-ownership.sh through ci/local-ci.sh's container() path
# in the situations that left stale containers behind during B0: normal
# completion, a failing command, a `timeout`-style TERM, a direct SIGTERM, a
# client killed with SIGKILL (the one mode no trap can cover, recovered by the
# run-id sweep that ci/validation.sh performs) and two concurrent validation
# sessions. Every scenario asserts that no container owned by the test is left
# running, that a container the test does not own survives untouched, and that
# stopping one session does not disturb the other session's container.
#
# SIGINT is deliberately not exercised: measured on this host (Fedora 45, bash
# 5.2), a SIGINT sent to a non-interactive wrapper does not reach it at all -
# not with a plain `wait`, not with a polling loop, not with `set -m` - so no
# trap in the wrapper can depend on it. The wrapper keeps running after Ctrl-C
# and its EXIT trap still removes the container when it finishes; `cleanup`
# recovers it immediately. See ci/container-ownership.sh.
#
# Nothing here builds OpenDesigner: the container actions are true, false and
# sleep. Pass a small local image (for example ubuntu:24.04) to keep the run
# cheap; the default is the reference CI image.
set -uo pipefail

ci_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
image="${1:-${OPENDESIGNER_CI_IMAGE:-opendesigner-ci-occt793:latest}}"
unrelated_name="opendesigner-cleanup-test-unrelated"
work_dir="$(mktemp -d -t opendesigner-cleanup-test.XXXXXX)"
pass=0
fail=0

mkdir -p "${work_dir}/src" "${work_dir}/build"

# Run ids used by this test. Names are listed explicitly rather than matched
# by prefix, so a container owned by an unrelated validation session can never
# make this test pass or fail.
test_names=(normal failing timeout term kill9 session-a session-b)

note() { printf 'cleanup-test: %s\n' "$*"; }

check() {
    local label="$1" ok="$2"
    if [ "${ok}" = "ok" ]; then
        note "PASS ${label}"
        pass=$((pass + 1))
    else
        note "FAIL ${label}"
        fail=$((fail + 1))
    fi
}

drop_test_containers() {
    local name
    for name in "${test_names[@]}"; do
        podman rm -f "opendesigner-ci-${name}" >/dev/null 2>&1 || true
    done
}

running_named() {
    local filter="name=^/opendesigner-ci-$1$"
    podman ps -q --filter "${filter}" 2>/dev/null | grep -c . || true
}

# A stopped container is still listed as `Stopping` for a moment, so cleanup
# is asserted with a bounded wait rather than a single sample.
wait_gone() {
    local name="$1" limit="${2:-40}" i=0
    while [ "${i}" -lt "${limit}" ]; do
        [ "$(running_named "${name}")" -eq 0 ] && return 0
        sleep 1
        i=$((i + 1))
    done
    return 1
}

wait_all_gone() {
    local name
    for name in "${test_names[@]}"; do
        wait_gone "${name}" || return 1
    done
    return 0
}

# One task-owned container run with the private staging mounts.
task() {
    local run_id="$1"; shift
    OPENDESIGNER_CI_RUN_ID="${run_id}" \
        OPENDESIGNER_CI_IMAGE="${image}" \
        OPENDESIGNER_CI_STAGE="${work_dir}/src" \
        OPENDESIGNER_CI_BUILD="${work_dir}/build" \
        "${ci_dir}/local-ci.sh" container-action "$@"
}

# Starts a task in the background and reports the wrapper pid, so the test can
# signal exactly that task and nothing else. `env` execs in place, so the pid
# reported here is the ci/local-ci.sh process itself.
task_start() {
    local run_id="$1"; shift
    env "OPENDESIGNER_CI_RUN_ID=${run_id}" \
        "OPENDESIGNER_CI_IMAGE=${image}" \
        "OPENDESIGNER_CI_STAGE=${work_dir}/src" \
        "OPENDESIGNER_CI_BUILD=${work_dir}/build" \
        "${ci_dir}/local-ci.sh" container-action "$@" >/dev/null 2>&1 &
    printf '%s\n' "$!"
}

podman_child_of() {
    local pid="$1" candidate
    for candidate in $(pgrep -P "${pid}" 2>/dev/null); do
        if grep -qa podman "/proc/${candidate}/cmdline" 2>/dev/null; then
            printf '%s\n' "${candidate}"
            return 0
        fi
    done
    return 1
}

scenario_normal() {
    local status=0
    task normal true >/dev/null 2>&1 || status=$?
    [ "${status}" -eq 0 ] || { note "normal: unexpected status ${status}"; return 1; }
    wait_all_gone
}

scenario_failure() {
    local status=0
    task failing false >/dev/null 2>&1 || status=$?
    [ "${status}" -ne 0 ] || { note "failure: the failing command reported success"; return 1; }
    wait_all_gone
}

scenario_timeout() {
    # Exactly what ci/validation.sh does for a container leg: a bounded
    # `timeout --signal=TERM --kill-after=...` around the client. The kill-after
    # has to outlast the cleanup path (a bounded `podman stop` plus a bounded
    # wait), so it matches validation.sh's 30 s rather than the stop grace.
    local status=0
    (
        OPENDESIGNER_CI_RUN_ID=timeout \
            OPENDESIGNER_CI_IMAGE="${image}" \
            OPENDESIGNER_CI_STAGE="${work_dir}/src" \
            OPENDESIGNER_CI_BUILD="${work_dir}/build" \
            timeout --signal=TERM --kill-after=30s 8 \
            "${ci_dir}/local-ci.sh" container-action sleep 300
    ) >/dev/null 2>&1 || status=$?
    [ "${status}" -ne 0 ] || { note "timeout: the task was not interrupted"; return 1; }
    wait_gone timeout
}

scenario_term() {
    local wrapper status=0
    wrapper="$(task_start term sleep 300)"
    sleep 5
    [ "$(running_named term)" -eq 1 ] || { note "term: the container never started"; return 1; }
    kill -TERM "${wrapper}" 2>/dev/null
    wait "${wrapper}" 2>/dev/null || status=$?
    wait_gone term
}

scenario_kill9_sweep() {
    local wrapper client status=0
    wrapper="$(task_start kill9 sleep 300)"
    sleep 5
    client="$(podman_child_of "${wrapper}")"
    [ -n "${client}" ] || { note "kill9: the podman client could not be located"; kill -TERM "${wrapper}" 2>/dev/null; return 1; }
    # No trap can run in a SIGKILLed client, and the wrapper is killed too so
    # its EXIT trap cannot help either: this is the B0-F002 leak.
    kill -KILL "${client}" 2>/dev/null
    kill -KILL "${wrapper}" 2>/dev/null
    wait "${wrapper}" 2>/dev/null || status=$?
    sleep 2
    [ "$(running_named kill9)" -ge 1 ] || { note "kill9: the container was already gone, the sweep is not exercised"; return 1; }
    OPENDESIGNER_CI_RUN_ID=kill9 bash -c \
        "source '${ci_dir}/container-ownership.sh'; container_ownership_sweep_run_id kill9" \
        >/dev/null 2>&1 || status=$?
    wait_gone kill9
}

scenario_concurrent() {
    local first second status=0
    first="$(task_start session-a sleep 20)"
    second="$(task_start session-b sleep 20)"
    sleep 5
    [ "$(running_named session-a)" -eq 1 ] && [ "$(running_named session-b)" -eq 1 ] \
        || { note "concurrent: both sessions did not start a container"; return 1; }
    kill -TERM "${first}" 2>/dev/null
    wait "${first}" 2>/dev/null || true
    wait_gone session-a || { note "concurrent: the stopped session kept its container"; return 1; }
    [ "$(running_named session-b)" -eq 1 ] || { note "concurrent: the surviving session lost its container"; return 1; }
    wait "${second}" 2>/dev/null || true
    wait_gone session-b
}

unrelated_alive() {
    local filter="name=^/${unrelated_name}$"
    podman ps -q --filter "${filter}" 2>/dev/null | grep -q .
}

main() {
    if ! command -v podman >/dev/null 2>&1; then
        note "podman is not installed: cannot run this test"
        exit 2
    fi
    podman image exists "${image}" 2>/dev/null || {
        note "image ${image} is not present: build it with ci/local-ci.sh image first"
        exit 2
    }

    drop_test_containers
    podman rm -f "${unrelated_name}" >/dev/null 2>&1 || true
    podman run -d --name "${unrelated_name}" "${image}" sleep 600 >/dev/null || {
        note "could not start the unrelated control container"
        exit 2
    }
    unrelated_alive || { note "the unrelated control container is not running"; exit 2; }

    scenario_normal && check "normal completion cleans up" ok || check "normal completion cleans up" no
    scenario_failure && check "command failure cleans up" ok || check "command failure cleans up" no
    scenario_timeout && check "bounded timeout stops the owned container" ok || check "bounded timeout stops the owned container" no
    scenario_term && check "SIGTERM stops the owned container" ok || check "SIGTERM stops the owned container" no
    scenario_kill9_sweep && check "SIGKILLed client recovered by the run-id sweep" ok || check "SIGKILLed client recovered by the run-id sweep" no
    scenario_concurrent && check "concurrent sessions clean only their own container" ok || check "concurrent sessions clean only their own container" no
    unrelated_alive && check "unrelated container preserved" ok || check "unrelated container preserved" no
    wait_all_gone && check "no task-owned container left running" ok || check "no task-owned container left running" no

    drop_test_containers
    podman rm -f "${unrelated_name}" >/dev/null 2>&1 || true
    rm -rf "${work_dir}" 2>/dev/null || true
    note "summary: ${pass} passed, ${fail} failed"
    [ "${fail}" -eq 0 ]
}

main
