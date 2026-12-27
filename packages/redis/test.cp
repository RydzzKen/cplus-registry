# Tests for redis module.
# RESP encode/decode tests run without a Redis server.
# Live tests run only when socket module + Redis server are available.
# Run from this directory:
#   cplus test.cp

from "./resp.cp" use encode_command, decode_reply, is_redis_error, redis_error_message

let failed = 0
fn check(name, cond) {
  if cond { print("ok", name) }
  else { failed = failed + 1; print("FAIL", name) }
}

# encode
let cmd = encode_command(["SET", "name", "budi"])
check("encode set", cmd == "*3\r\n$3\r\nSET\r\n$4\r\nname\r\n$4\r\nbudi\r\n")
check("encode ping", encode_command(["PING"]) == "*1\r\n$4\r\nPING\r\n")

# decode simple string
let r1 = decode_reply("+OK\r\n")
check("decode simple ok", r1["ok"] == true and r1["value"] == "OK" and r1["rest"] == "")

# decode integer
let r2 = decode_reply(":1000\r\n")
check("decode integer", r2["ok"] == true and r2["value"] == 1000)

# decode bulk string
let r3 = decode_reply("$5\r\nhello\r\n")
check("decode bulk", r3["ok"] == true and r3["value"] == "hello")

# decode nil bulk
let r4 = decode_reply("$-1\r\n")
check("decode nil bulk", r4["ok"] == true and r4["value"] == nil)

# decode array
let r5 = decode_reply("*2\r\n$3\r\nfoo\r\n$3\r\nbar\r\nrest")
check("decode array ok", r5["ok"] == true)
check("decode array len", len(r5["value"]) == 2)
check("decode array v0", r5["value"][0] == "foo")
check("decode array v1", r5["value"][1] == "bar")
check("decode array rest", r5["rest"] == "rest")

# decode redis error
let r6 = decode_reply("-ERR unknown command\r\n")
check("decode error ok", r6["ok"] == true)
check("decode error type", is_redis_error(r6["value"]) == true)
check("decode error msg", redis_error_message(r6["value"]) == "ERR unknown command")

# incomplete
let r7 = decode_reply("$5\r\nhel")
check("incomplete", r7["ok"] == false and r7["error"] == "incomplete")

# nested array with integer and bulk
let r8 = decode_reply("*3\r\n:1\r\n+OK\r\n$2\r\nhi\r\n")
check("nested mixed", r8["ok"] == true and r8["value"][0] == 1 and r8["value"][1] == "OK" and r8["value"][2] == "hi")

# nil array
let r9 = decode_reply("*-1\r\n")
check("nil array", r9["ok"] == true and r9["value"] == nil)

# negative integer
let r10 = decode_reply(":-5\r\n")
check("negative int", r10["ok"] == true and r10["value"] == -5)

print("redis resp tests: done")

# Optional live test
try {
  from "./client.cp" use connect
  let live = connect("127.0.0.1", 6379, {"timeout": 1})
  if live == nil {
    print("skip live redis tests (no server at 127.0.0.1:6379)")
  } else {
    print("running live redis tests")
    check("live ping", live.ping() == "PONG")
    check("live set", live.set("cplus_redis_test_key", "hello") == "OK")
    check("live get", live.get("cplus_redis_test_key") == "hello")
    let n = live.incr("cplus_redis_test_counter")
    check("live incr number", type(n) == "number")
    check("live exists", live.exists("cplus_redis_test_key") == 1)
    check("live expire", live.expire("cplus_redis_test_key", 30) == 1)
    let ttl = live.ttl("cplus_redis_test_key")
    check("live ttl > 0", type(ttl) == "number" and ttl > 0)
    check("live del", live.del("cplus_redis_test_key") >= 0)
    check("live del counter", live.del("cplus_redis_test_counter") >= 0)
    check("live missing get nil", live.get("cplus_redis_test_key") == nil)
    check("live command", live.command(["PING", "yo"]) == "yo")
    live.close()
    print("live redis tests: ok")
  }
} catch e {
  print("skip live redis tests (" + str(e) + ")")
}

if failed > 0 {
  print("redis tests: FAILED", failed)
  exit(1)
}
print("redis tests: ok")
