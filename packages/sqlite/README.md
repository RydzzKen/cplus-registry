# sqlite

An external C+ module that provides a small SQLite API. It uses the C+ runtime's
`sqlite_native` binding for database access and keeps connection handles behind
an ordinary C+ dictionary.

```cplus
import "sqlite"

let db = sqlite.open("app.db")
db.exec("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, body TEXT)")
db.exec("INSERT INTO notes (body) VALUES (?)", ["hello"])

let rows = db.query("SELECT id, body FROM notes WHERE id = ?", [1])
print(rows[0].body)
db.close()
```

Install the wrapper from the registry with `cplus install sqlite`. It is pure
C+; the interpreter must include `sqlite_native`, and the system SQLite runtime
library (`libsqlite3`) must be available.

## API

| Function | Result |
|---|---|
| `sqlite.open(path)` | Open or create a database and return a connection |
| `db.query(sql[, params])` | Array of row dictionaries |
| `db.exec(sql[, params])` | `{"changes": number, "last_id": number-or-string}` |
| `db.begin()` | Start a transaction |
| `db.commit()` | Commit the current transaction |
| `db.rollback()` | Roll back the current transaction |
| `db.close()` | Close the connection |
| `sqlite.version()` | SQLite runtime version |

Parameters are passed as an array and bound to SQL placeholders in order:

```cplus
db.exec("INSERT INTO users (name, active) VALUES (?, ?)", ["Ayu", true])
let rows = db.query("SELECT * FROM users WHERE name = ?", ["Ayu"])
```

Values may be `nil`, booleans, numbers, floats, or strings. Each call accepts
one SQL statement. Use `query` for rows and `exec` for statements that do not
need results. BLOB values and text containing NUL bytes are not supported by C+
strings. SQLite integers outside C+'s 32-bit integer range are returned as
strings to avoid losing precision.

The connection uses a 5-second busy timeout. Calls are synchronous; Harbor
currently handles one request at a time, so a slow query blocks the server.
Always close connections when finished and do not concatenate untrusted values
into SQL—use `?` parameters.

## Harbor example

```cplus
import "harbor"
import "sqlite"

let db = sqlite.open("app.db")
db.exec("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, body TEXT)")

let app = harbor.new()
app.get("/notes", fn(req) {
  return harbor.json(db.query("SELECT id, body FROM notes ORDER BY id"))
})
app.listen(8080)
```
