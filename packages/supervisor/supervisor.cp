# supervisor - external C+ wrapper around the built-in supervisor_native driver.
#
#   import "supervisor"
#   let sup = supervisor.start([
#     supervisor.child("worker", worker, {"restart": "permanent"})
#   ])
#   ...
#   sup.stop()

import "supervisor_native"

# child(id, start [, opts]) builds a child spec dictionary. `opts` may contain
# args, restart, shutdown, and type; id and start are set from the arguments.
fn child(id, start, opts = {}) {
  let spec = {}
  for key in opts {
    spec[key] = opts[key]
  }
  spec["id"] = id
  spec["start"] = start
  return spec
}

fn start(specs, opts = {}) {
  let handle = supervisor_native.start(specs, opts)
  let sup = {}

  fn stop(timeout_ms = 5000) {
    return supervisor_native.stop(handle, timeout_ms)
  }
  fn wait() {
    return supervisor_native.wait(handle)
  }
  fn status() {
    return supervisor_native.status(handle)
  }
  fn reason() {
    return supervisor_native.reason(handle)
  }
  fn which_children() {
    return supervisor_native.which_children(handle)
  }
  fn count_children() {
    return supervisor_native.count_children(handle)
  }
  fn restart_child(id) {
    return supervisor_native.restart_child(handle, id)
  }
  fn terminate_child(id) {
    return supervisor_native.terminate_child(handle, id)
  }

  sup["stop"] = stop
  sup["wait"] = wait
  sup["status"] = status
  sup["reason"] = reason
  sup["which_children"] = which_children
  sup["count_children"] = count_children
  sup["restart_child"] = restart_child
  sup["terminate_child"] = terminate_child
  return sup
}

# run(specs [, opts]) blocks in the current coroutine until the supervisor
# stops or fails. A restart-intensity failure is raised as a catchable error.
fn run(specs, opts = {}) {
  return supervisor_native.run(specs, opts)
}
