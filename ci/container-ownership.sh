# Task-owned container identity and bounded cleanup (B0-F002).
#
# Sourced by ci/local-ci.sh and ci/validation.sh. Podman detaches its container
# from the client process: killing or timing out the client does not stop the
# container, and the client does not even die on SIGTERM while attached. That is
# how the stale 26-hour validation containers arose during B0. This file gives
# every validation task its own container identity and guarantees a bounded,
# ownership-checked cleanup on normal exit, command failure, interruption and
# timeout.
#
# Ownership rules:
#   - the container name is derived from the task run id, so it is unique per
#     validation task and two concurrent sessions never collide;
#   - the container id is captured with --cidfile into a private temp dir;
#   - cleanup only ever acts on that id, or on the exact name of this task's
#     run id. It never stops or removes anything else: no `podman stop --all`,
#     no `podman rm -a`, no host process signals beyond this task's client.
#   - every stop is bounded in time, and a container that survives the bound is
#     reported with the command to inspect it rather than chased further.

container_ownership_client_pid=''

container_ownership_init() {
    local run_id
    run_id="${OPENDESIGNER_CI_RUN_ID:-pid-$$}"
    OPENDESIGNER_CI_RUN_ID="${run_id}"
    container_name="opendesigner-ci-${run_id}"
    ownership_dir="$(mktemp -d)"
    cid_file="${ownership_dir}/${container_name}.cid"
    container_ownership_stop_grace="${OPENDESIGNER_CI_STOP_GRACE:-5}"
    container_ownership_wait_budget="${OPENDESIGNER_CI_WAIT_BUDGET:-10}"

    trap 'container_ownership_cleanup' EXIT
    trap 'container_ownership_handle_signal INT 130' INT
    trap 'container_ownership_handle_signal TERM 143' TERM
}

container_ownership_id() {
    [ -n "${cid_file:-}" ] && [ -s "${cid_file}" ] || return 1
    cat "${cid_file}"
}

# True when the container this task started is still running.
container_ownership_running() {
    local id
    id="$(container_ownership_id)" || return 1
    [ -n "${id}" ] || return 1
    podman ps -q --no-trunc --filter "id=${id}" 2>/dev/null | grep -q .
}

# Count of running containers owned by this task.
container_ownership_owned_count() {
    podman ps -q --filter "name=^/opendesigner-ci-${OPENDESIGNER_CI_RUN_ID:-none}$" \
        2>/dev/null | grep -c . || true
}

# Stop the podman client of this task. The client ignores SIGTERM while attached
# to a running container, so the bound ends with SIGKILL: the client is ours,
# the container is handled by container_ownership_cleanup.
container_ownership_stop_client() {
    local waited=0
    [ -n "${container_ownership_client_pid}" ] || return 0
    kill -0 "${container_ownership_client_pid}" 2>/dev/null || return 0
    kill -TERM "${container_ownership_client_pid}" 2>/dev/null || true
    while [ "${waited}" -lt 5 ]; do
        kill -0 "${container_ownership_client_pid}" 2>/dev/null || return 0
        sleep 1
        waited=$((waited + 1))
    done
    kill -KILL "${container_ownership_client_pid}" 2>/dev/null || true
    wait "${container_ownership_client_pid}" 2>/dev/null || true
    container_ownership_client_pid=''
}

container_ownership_handle_signal() {
    local signal="$1" status="$2"
    trap - "${signal}"
    printf 'cleanup: %s received by the validation task %s\n' \
        "${signal}" "${OPENDESIGNER_CI_RUN_ID:-unknown}" >&2
    container_ownership_stop_client
    container_ownership_cleanup
    exit "${status}"
}

container_ownership_cleanup() {
    local status=$? id waited=0
    [ -n "${cid_file:-}" ] || return "${status}"
    id="$(container_ownership_id)" || true
    if [ -n "${id}" ] && podman ps -q --no-trunc --filter "id=${id}" 2>/dev/null | grep -q .; then
        printf 'cleanup: stopping task-owned container %s (%s)\n' \
            "${container_name}" "${id:0:12}" >&2
        podman stop --time="${container_ownership_stop_grace}" "${id}" \
            >/dev/null 2>&1 || true
        while [ "${waited}" -lt "${container_ownership_wait_budget}" ]; do
            podman ps -q --no-trunc --filter "id=${id}" 2>/dev/null | grep -q . || break
            sleep 1
            waited=$((waited + 1))
        done
        if podman ps -q --no-trunc --filter "id=${id}" 2>/dev/null | grep -q .; then
            printf 'cleanup: %s is still running after a %ss stop; it is not chased further.\n' \
                "${container_name}" "${container_ownership_stop_grace}" >&2
            printf 'cleanup: inspect it with: podman ps --filter id=%s\n' "${id}" >&2
        fi
    fi
    rm -f "${cid_file}" 2>/dev/null || true
    rmdir "${ownership_dir}" 2>/dev/null || true
    return "${status}"
}

# Recovery sweep for the one mode no trap can cover: if the client itself was
# SIGKILLed, nothing inside it runs, so the caller (ci/validation.sh) stops the
# containers of that single run id. The filter is that exact name, so no other
# session's container can be caught by it.
container_ownership_sweep_run_id() {
    local run_id="${1:-${OPENDESIGNER_CI_RUN_ID:-}}" prefix count
    [ -n "${run_id}" ] || {
        printf 'cleanup: no run id given, refusing to sweep by a broad filter\n' >&2
        return 1
    }
    prefix="opendesigner-ci-${run_id}"
    count="$(podman ps -q --filter "name=^/${prefix}$" 2>/dev/null | grep -c . || true)"
    if [ "${count}" -gt 0 ]; then
        printf 'cleanup: stopping %s container(s) owned by run %s\n' "${count}" "${run_id}" >&2
        podman ps -q --filter "name=^/${prefix}$" 2>/dev/null \
            | xargs -r -n1 podman stop --time="${container_ownership_stop_grace:-5}" \
            >/dev/null 2>&1 || true
    fi
    count="$(podman ps -q --filter "name=^/${prefix}$" 2>/dev/null | grep -c . || true)"
    [ "${count}" -eq 0 ]
}

# A previous run of this task can leave its container running when the client
# was killed; free the name before starting the next stage.
container_ownership_free_name() {
    local stale
    stale="$(podman ps -q --filter "name=^/${container_name}$" 2>/dev/null | head -1)"
    [ -n "${stale}" ] || return 0
    printf 'cleanup: reusing task-owned container %s left running by an earlier stage\n' \
        "${container_name}" >&2
    podman stop --time="${container_ownership_stop_grace:-5}" "${stale}" >/dev/null 2>&1 || true
}

# Runs a command in the background and waits for it, so a signal with a trap
# interrupts the wait and the cleanup can run. A direct foreground call would
# defer the trap until the podman client exits on its own, which never happens
# under a timeout.
container_ownership_run() {
    "$@" &
    container_ownership_client_pid=$!
    wait "${container_ownership_client_pid}"
    local status=$?
    if [ "${status}" -ge 128 ] && kill -0 "${container_ownership_client_pid}" 2>/dev/null; then
        container_ownership_stop_client
    fi
    return "${status}"
}
