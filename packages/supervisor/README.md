# supervisor

An Elixir/OTP-style supervisor for C+, built on the runtime's `supervisor_native`
driver. It starts child coroutines, watches them finish or fail, and applies the
`one_for_one`, `one_for_all`, or `rest_for_one` restart strategy. The public C+
wrapper keeps the supervisor handle behind an ordinary dictionary, so the
runtime binding can stay small while the module follows the registry's
method-style API.

```cplus
import "supervisor"
import "threading"

let worker_count = {"n": 0}

fn worker() {
  worker_count["n"] = worker_count["n"] + 1
  while true {
    # do work; sleep releases the run token
    threading.sleep(100)
  }
}

let sup = supervisor.start([
  supervisor.child("worker", worker, {"restart": "permanent"})
])

# ... later
sup.stop()
```

Install the wrapper from the registry with `cplus install supervisor`. It is
pure C+; the interpreter must include the built-in `supervisor_native` driver
(current C+ releases do).

## API

| Function | Result |
|---|---|
| `supervisor.start(specs[, opts])` | Start a supervisor and return a handle |
| `supervisor.run(specs[, opts])` | Start and block until the supervisor stops; raises on failure |
| `supervisor.child(id, start[, opts])` | Build a child spec dictionary |
| `sup.stop([timeout_ms])` | Stop the supervisor and its children; `true` if stopped in time |
| `sup.wait()` | Block until the supervisor stops; raises on failure |
| `sup.status()` | `"running"`, `"stopped"`, or `"failed"` |
| `sup.reason()` | Failure reason, or `nil` |
| `sup.which_children()` | Array of child state dictionaries |
| `sup.count_children()` | `{"specs", "active", "workers", "supervisors"}` |
| `sup.restart_child(id)` | Start a child that is not running; `true` |
| `sup.terminate_child(id)` | Stop a child without triggering a restart; `true` if it was alive |

`stop` defaults to a 5000 ms timeout; pass `-1` to wait indefinitely.

### Child specs

| Key | Meaning |
|---|---|
| `id` | Unique string or number identifying the child |
| `start` | Regular (not `async`) function called for every start |
| `args` | Optional array of arguments, deep-copied for each start |
| `restart` | `"permanent"` (default), `"transient"`, or `"temporary"` |
| `shutdown` | Milliseconds to wait on stop (default 5000) or `"brutal_kill"` |
| `type` | `"worker"` (default) or `"supervisor"` |

`permanent` children are restarted after any exit, `transient` children only
after an error, and `temporary` children never. `supervisor.child` copies the
options dictionary, so the caller's dictionary is not modified.

### Options

| Key | Default | Meaning |
|---|---|---|
| `strategy` | `"one_for_one"` | Which children to restart |
| `max_restarts` | `3` | Restart budget inside the window |
| `max_seconds` | `5` | Window length for the restart budget (number, may be fractional) |
| `tick_ms` | `50` | Monitor polling interval |

`one_for_one` restarts only the child that exited. `one_for_all` restarts every
child. `rest_for_one` restarts the failed child and every child declared after
it. A restart budget is shared by the supervisor: exceeding it raises a
catchable runtime error, and `sup.status()` becomes `"failed"` with the reason
available through `sup.reason()`.

```cplus
let sup = supervisor.start(specs, {
  "strategy": "rest_for_one",
  "max_restarts": 5,
  "max_seconds": 10
})
try {
  sup.wait()
} catch e {
  print("supervisor failed:", sup.reason())
}
```

## Children

A child is an ordinary coroutine, so it has its own call stack, locals, and
`threading.local` values. Module globals are shared with the rest of the
program: a restart does **not** reset them. A child stops when its function
returns; that exit is treated as a normal exit for the restart policy.

`which_children()` returns one dictionary per spec:

```cplus
[{"id": "worker", "type": "worker", "pid": 12, "alive": true,
  "restarts": 0, "error": nil}]
```

`pid` is the runtime coroutine id and is `nil` while the child is not running.
`error` is the first line of the child's last uncaught error, or `nil`.

Nested supervisors are supported by starting one inside a child and waiting for
it, tagging the outer spec as `"type": "supervisor"`:

```cplus
fn group() {
  let inner = supervisor.start([
    supervisor.child("leaf", leaf)
  ])
  inner.wait()
}

let outer = supervisor.start([
  supervisor.child("group", group, {"type": "supervisor"})
])
```

## Cancellation and shutdown

Stopping or terminating a child uses cooperative cancellation. The child exits
at the next interpreter checkpoint, park, yield, or when a blocking native call
returns. A child stuck in a long C call (for example a slow HTTP request) is
cancelled only after that call returns; if it outlives its `shutdown` budget it
becomes a daemon and the supervisor continues without waiting for it.

`"brutal_kill"` marks the child as a daemon immediately instead of waiting.
Daemon children do not keep an otherwise finished program alive, and the
runtime cancels them during shutdown.

`exit(n)` inside a child exits the whole process, exactly as it does for
`threading` threads. Use `error(msg)` for a child failure that should be caught
by the supervisor restart policy.

## Limitations

- Supervision is cooperative: there are no preemptive kills, links, monitors, or
  mailboxes. Children cannot send messages to their supervisor.
- A restart re-runs the `start` function's coroutine; it does not undo side
  effects or reset shared module globals.
- Calls that block in native code delay cancellation until they return.
- Supervisor state lives in the interpreter process and is not persisted.
