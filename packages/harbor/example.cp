# harbor example: a small HTTP server.
#
# Put harbor.cp in a `modules/` directory next to this file, then run:
#   cplus example.cp
#
# Try:
#   curl http://127.0.0.1:8080/
#   curl http://127.0.0.1:8080/hello/budi
#   curl 'http://127.0.0.1:8080/api/greet?name=budi'
#   curl -X POST --data 'halo' http://127.0.0.1:8080/echo
#   curl http://127.0.0.1:8080/slow

import "harbor"
import "threading"

let app = harbor.new()

app.get("/", fn(req) {
  return harbor.html("<h1>Hello from C+</h1>")
})

app.get("/hello/:name", fn(req) {
  return "Hello, " + req.params.name
})

app.get("/api/greet", fn(req) {
  let name = req.query["name"]
  if name == nil { name = "world" }
  return harbor.json({"message": "Hello, " + name, "path": req.path})
})

app.post("/echo", fn(req) {
  return harbor.text(req.body)
})

app.get("/old", fn(req) {
  return harbor.redirect("/hello/dunia")
})

# Handler async: sleep melepas run token, jadi request lain tetap dilayani.
app.get("/slow", async fn(req) {
  threading.sleep(1000)
  return "slow response finished"
})

app.fallback(fn(req) {
  return harbor.status(404, "No route for " + req.path)
})

app.listen(8080)
