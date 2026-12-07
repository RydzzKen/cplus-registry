# sqlite - external C+ wrapper around the built-in sqlite_native driver.
#
#   import "sqlite"
#   let db = sqlite.open("app.db")
#   db.exec("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, body TEXT)")
#   let rows = db.query("SELECT * FROM notes WHERE id = ?", [1])

import "sqlite_native"

fn open(path) {
  let handle = sqlite_native.open(path)
  let db = {}

  fn query(sql, params = []) {
    return sqlite_native.query(handle, sql, params)
  }
  fn exec(sql, params = []) {
    return sqlite_native.exec(handle, sql, params)
  }
  fn begin() { return sqlite_native.begin(handle) }
  fn commit() { return sqlite_native.commit(handle) }
  fn rollback() { return sqlite_native.rollback(handle) }
  fn close() { return sqlite_native.close(handle) }

  db["query"] = query
  db["exec"] = exec
  db["begin"] = begin
  db["commit"] = commit
  db["rollback"] = rollback
  db["close"] = close
  return db
}

fn version() {
  return sqlite_native.version()
}
