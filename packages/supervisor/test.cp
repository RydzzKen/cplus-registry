# Tests for the supervisor wrapper. Run from this directory:
#   cplus test.cp
# The script exits non-zero (via division by zero) when a check fails.

import "./supervisor"
import "threading"

let failed = 0

fn check(name, condition) {
  if condition {
    print("ok", name)
  } else {
    failed = failed + 1
    print("FAIL", name)
  }
}

# A temporary child runs once and is not restarted after a normal exit.
let runs = {"n": 0}
fn once() {
  runs["n"] = runs["n"] + 1
  threading.sleep(5)
}

let sup = supervisor.start([
  supervisor.child("once", once, {"restart": "temporary"})
], {"tick_ms": 2})
threading.sleep(60)
check("temporary runs once", runs["n"] == 1)
check("temporary not alive", sup.which_children()[0]["alive"] == false)
check("status running", sup.status() == "running")
check("count children", sup.count_children()["specs"] == 1)
check("stop while idle", sup.stop(2000) == true)
check("status stopped", sup.status() == "stopped")

# A permanent child that fails is restarted, keeping the same spec id.
let attempts = {"n": 0}
fn flaky() {
  attempts["n"] = attempts["n"] + 1
  if attempts["n"] == 1 {
    error("first attempt fails")
  }
  while true {
    threading.sleep(10)
  }
}

let sup2 = supervisor.start([
  supervisor.child("flaky", flaky)
], {"tick_ms": 2, "max_restarts": 5})
threading.sleep(80)
let child = sup2.which_children()[0]
check("permanent restarted", attempts["n"] == 2)
check("permanent alive", child["alive"] == true)

# terminate_child stops a running child without triggering a restart.
check("terminate child", sup2.terminate_child("flaky") == true)
check("terminated not alive", sup2.which_children()[0]["alive"] == false)
check("restart child", sup2.restart_child("flaky") == true)
threading.sleep(40)
check("restarted alive", sup2.which_children()[0]["alive"] == true)
check("restart count kept", sup2.which_children()[0]["restarts"] == 1)
sup2.stop(2000)

# one_for_one restarts only the failed child; one_for_all restarts everyone.
fn strategy_runs(strategy) {
  let state = {"a": 0, "b": 0}
  fn worker_a() {
    state["a"] = state["a"] + 1
    while true { threading.sleep(10) }
  }
  fn worker_b() {
    state["b"] = state["b"] + 1
    if state["b"] == 1 { error("b fails once") }
    while true { threading.sleep(10) }
  }
  let s = supervisor.start([
    supervisor.child("a", worker_a),
    supervisor.child("b", worker_b)
  ], {"strategy": strategy, "tick_ms": 2, "max_restarts": 10})
  threading.sleep(100)
  s.stop(2000)
  return state
}

let one = strategy_runs("one_for_one")
check("one_for_one keeps sibling", one["a"] == 1 and one["b"] == 2)
let all = strategy_runs("one_for_all")
check("one_for_all restarts siblings", all["a"] == 2 and all["b"] == 2)

# Restart intensity is a catchable runtime error.
fn always_fails() {
  error("always fails")
}
let sup3 = supervisor.start([
  supervisor.child("bad", always_fails)
], {"tick_ms": 2, "max_restarts": 1, "max_seconds": 1})
try {
  sup3.wait()
  check("intensity raised", false)
} catch e {
  check("intensity raised", e != nil)
}
check("failed status", sup3.status() == "failed")
check("reason recorded", sup3.reason() != nil)

# Invalid specs are rejected with a catchable error.
try {
  supervisor.start([{"id": "x", "start": 1}])
  check("invalid start rejected", false)
} catch e {
  check("invalid start rejected", e != nil)
}

try {
  supervisor.start([], {"strategy": "nope"})
  check("invalid strategy rejected", false)
} catch e {
  check("invalid strategy rejected", e != nil)
}

if failed > 0 {
  print("gagal", failed)
  let zero = 0
  print(zero / zero)
}
