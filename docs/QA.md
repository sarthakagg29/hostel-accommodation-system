# Questions and answers about the project

Questions someone might ask about the hostel system, with short answers. The answers use the same names as the code, so you can open the file while explaining.

## The big picture

**What does the app do?**
It manages hostel rooms. Anyone can see rooms and students. A warden logs in to allot a room to a student, vacate a room, or add a student.

**Walk me through what happens when the warden clicks "Allot room".**
The JavaScript in `app.js` sends a POST request with the roll number, hostel and room as JSON to `/api/allot`. The Crow server in `server_main.cpp` checks the session cookie, then passes the data to `allot()` in `ApiHandlers.cpp`. That calls `HostelService::allot()`, which checks the rules inside a database transaction and inserts the row. The reply goes back as JSON, and the page shows the message and reloads the lists.

**Why did you split it into layers?**
Each layer has one job. `Database` talks to SQLite, `HostelService` holds the rules, `ApiHandlers` turns results into status codes and JSON, and `server_main.cpp` only connects all that to the web framework. Because of this I could test the rules and the API logic without starting a server, and the terminal menu reuses the same rules.

**Why C++ for a web app?**
It's a learning project. I wanted to see how the pieces of a backend fit together without a framework hiding them, and C++ makes you handle things like resource cleanup yourself.

## C++ and object-oriented design

**What is RAII and where do you use it?**
It means an object owns a resource and releases it in its destructor. `Database` opens SQLite in the constructor and closes it in the destructor. `Transaction` begins a transaction in the constructor and rolls back in the destructor if `commit()` was never called. So even if an exception is thrown, nothing is left open or half-done.

**Why is the copy constructor of `Database` deleted?**
Two copies would hold the same `sqlite3*` pointer, and both destructors would close it, which is a double free. Deleting the copy makes that a compile error.

**Why does `HostelService` throw `AllotmentError` instead of returning false?**
A bool can't say why something failed. The exception carries a message such as "Room 101 in Block A is full". The API layer catches only `AllotmentError` and turns it into a 400. Any other exception is an unexpected bug and becomes a 500.

**Why `std::optional` for `findStudent` and `findRoom`?**
Not finding a student is a normal result, not an error. `optional` forces the caller to handle that case.

**Where is encapsulation in the code?**
`Room` knows its own capacity and occupancy, so it answers `isFull()`, `freeBeds()` and `accepts(gender)` itself. The service just asks the room, and the rule isn't repeated elsewhere.

**Why is `hostel_core` a separate library in CMake?**
The terminal menu, the web server and the tests all use the same code. It's compiled once, and the menu and tests still build even if Crow isn't downloaded.

## Database

**Which tables are there?**
`hostels`, `rooms`, `students`, `allotments` and `users`. A room belongs to a hostel. An allotment links one student to one room.

**How does the database stop a student getting two rooms?**
`student_id` is `UNIQUE` in `allotments`. Even if the C++ code had a bug, the database would refuse the second row.

**Why not just put a `room_id` column on the students table?**
A separate `allotments` table keeps who-lives-where apart from student details. Occupancy is just the count of rows for a room, and vacating a room is deleting one row.

**What do the `CHECK` constraints do?**
They stop bad data at the lowest level: capacity must be above 0, gender must be M or F, a hostel is boys or girls.

**Why `PRAGMA foreign_keys = ON`?**
SQLite ignores foreign keys unless you turn them on for each connection. Without it you could allot a room that doesn't exist.

## Allotment and transactions

**What stops two people getting the last bed?**
`allot()` opens a transaction with `BEGIN IMMEDIATE`, which takes the write lock straight away. Only then does it check the student, the room and the capacity, and insert. A second request has to wait, and when it gets its turn it sees the bed is already gone. I tested this by starting six programs at the same time for two beds. Exactly two always won. That test is now part of `ctest` (`room_test`): six threads, each with its own database connection, race for two beds, and exactly two must win with no "database is locked" errors. When I changed `BEGIN IMMEDIATE` to a plain `BEGIN` the test failed.

**Isn't the `UNIQUE` constraint enough?**
It only prevents one student having two rooms. It can't count capacity, so the capacity check has to be in code, inside the transaction.

**What happens if something fails halfway through?**
The `Transaction` object is destroyed during the exception, its destructor sees that `commit()` wasn't called, and it rolls back.

**Which rules does `allot()` check, and in what order?**
The student exists, the student has no room yet, the room exists, the hostel's kind matches the student's gender, and the room isn't full.

## Rooms and batch actions

**How does the warden add a room, and what is checked?**
`POST /api/rooms` with hostel, room number, capacity and an optional description. The server checks that the hostel exists, that the room number is not already used in that hostel, that capacity is a whole number from 1 to 20, and that the room number (10 characters) and description (200 characters) are not too long or broken by line breaks. The database also has `UNIQUE (hostel_id, room_no)` and `CHECK (capacity > 0)` as a second line of defence.

**Why is capacity sent as text?**
My Crow layer only reads string fields, to keep the code that touches the library tiny and easy to get right. The service checks that the text is only digits and in range, so `3.5`, `abc`, `-1` and `1e1` are all refused.

**What does "all or nothing" mean for a batch?**
`allotMany()` opens one transaction, runs the normal checks for each student in turn, and commits only at the end. If student number three breaks a rule, an exception leaves the function, the `Transaction` destructor rolls back, and students one and two are undone as well. The error says `Nothing was changed` and names the student. I proved the test works by changing the code so each student had their own transaction, and the test failed.

**Why do batches fit in a room when capacity is checked per student?**
Each student is inserted inside the same transaction, so when the next student's check counts the room's beds it already sees the earlier ones. A batch of three for two free beds fails on the third.

**Why did you split `allot()` into two functions?**
`allot()` opens the transaction and calls `allotInTransaction()`, which has the checks and the insert. The batch calls `allotInTransaction()` once per student inside its own single transaction. Same rules, no copy of the code, and no transaction inside a transaction (SQLite does not allow that).

**How does an old database get the description column?**
`CREATE TABLE IF NOT EXISTS` does not change a table that exists. So `setupDatabase()` first looks at `PRAGMA table_info(rooms)` and runs `ALTER TABLE ... ADD COLUMN` if `description` is missing. Existing rows keep their data. A test builds an old-style database, upgrades it, and checks nothing was lost and that running it again changes nothing.

**Why is a description safe to show on the page?**
The server stores it as plain text with a bound `?` value, and the page shows it with `textContent`, so `<script>` is displayed as text and never runs. A test and a browser check both use a description with HTML in it.

**Why "Empty room" asks for confirmation?**
It removes everybody from a room in one click, so the page asks first. The server does not depend on that. The route needs the warden login either way.

## The API and Crow

**What is a REST API?**
A set of URLs where each one stands for something (rooms, students) and the HTTP method says what to do with it: GET reads, POST changes. The data goes back and forth as JSON.

**Why is changing data done with POST and not GET?**
GET must be safe to repeat, for example when a browser prefetches a link. Anything that changes data goes through POST.

**What do the status codes mean?**
200 done, 201 created, 400 the request broke a rule (the message says why), 401 not logged in or wrong login, 500 an unexpected server error. For a 500 the real error goes to the server log and the client only gets a generic message, so no internals leak.

**Why is there a mutex in the server?**
Crow can handle requests on several threads, but there is only one database connection and one list of sessions. The mutex lets one request use them at a time. Without it two requests could mix their transactions on the same connection.

**Why did you build the JSON by hand?**
The output is simple, and doing it myself meant I could test it with no library. The one tricky part is escaping quotes, backslashes and newlines, and a test covers that.

**Why does the server only serve three fixed files?**
The routes `/`, `/style.css` and `/app.js` each name their file. If the file name came from the URL, someone could ask for `../../hostel.db` (path traversal).

## Login and security

**How are passwords stored?**
Never as the password. I store a PBKDF2-HMAC-SHA256 hash with 600000 rounds and a random salt, in the form `pbkdf2-sha256$rounds$salt$hash`. The slowness is on purpose, because it makes guessing passwords expensive. I checked my output against Python's own PBKDF2 and it matched.

**Why a salt?**
Two people with the same password get different hashes, and an attacker can't use one precomputed table against all of them.

**How does a session work?**
After a correct login the server makes a random 256-bit token and remembers it in memory with an expiry time. The token goes to the browser in a cookie. On every protected request the server looks the cookie's token up. It expires after 4 hours.

**What do `HttpOnly` and `SameSite=Strict` on the cookie do?**
`HttpOnly` means JavaScript on the page can't read the cookie, so an injected script can't steal it. `SameSite=Strict` means the browser doesn't send the cookie on requests started from other websites, which blocks cross-site request forgery.

**Why does a wrong username give the same answer as a wrong password?**
So nobody can use the login form to find out which usernames exist. The server also checks a dummy hash when the username is unknown, so both cases take the same time.

**How do you stop SQL injection?**
Every value is bound to a `?` placeholder and never joined into the SQL text. Tests send `S001' OR '1'='1` and a `DROP TABLE` as input, and both are treated as plain text.

**How do you stop XSS?**
The page puts everything on screen with `textContent`, never `innerHTML`. A student named `<img src=x onerror=...>` is shown as text, and the script doesn't run.

**The page hides the forms from visitors. Is that the security?**
No, it's only for looks. Anyone can call the API with `curl`, so the server checks the login on every change. A test sends changes without a login and gets 401.

**Where does the warden's first password come from?**
On the first start the server makes a random 12-character password and prints it once. You can set your own, or reset a forgotten one, with the `HOSTEL_WARDEN_PASSWORD` environment variable.

## Frontend

**Why plain JavaScript and no framework?**
It's a small page, and plain JavaScript keeps every step visible. It also needs no build tools or downloads.

**Why does the page reload all the data after every action?**
The server is the single source of truth, and reloading is the simplest way to keep the page matching it. For hostel-sized data it's instant.

**The page only offers rooms that match the student's gender. Why does the server check again?**
The page is a convenience and the server is the authority. If the page is out of date, or someone skips the page entirely, the server still refuses a wrong allotment. I tested this by filling a room behind the page's back and then trying to allot.

## Testing

**How did you test it?**
Three C++ test programs run with CTest. One covers the API logic and rules, JSON escaping and injection attempts. One covers hashing, login, sessions, expiry and cookies. The third covers adding rooms, batch allot and vacate, upgrading an old database, and six connections racing for two beds. I also checked the page in a real browser.

**How do you know the tests would catch a bug?**
I broke the code on purpose. I made the gender rule always say yes, I made the password check always pass, I gave each student in a batch their own transaction, and I removed the duplicate check and the upgrade step. The tests failed every time. Then I restored the code.

**What isn't tested?**
The Crow route code, which is a thin layer, and the JavaScript, which I only checked by hand in a browser.

## Limits

**What would you do next?**
Student accounts so each student sees their own room, a limit on failed logins, sessions stored in the database so they survive a restart, HTTPS, and room change requests.

**Why can't it handle thousands of users?**
There's one database connection shared behind a mutex, and SQLite allows one writer at a time. That's fine for a hostel. A bigger system would use a database server and a connection pool.
