# Hostel Accommodation System

A small web app for managing hostel rooms. Students and visitors can see which rooms are free. The warden logs in to give students rooms, take them away, add new students and add new rooms.

The backend is written in C++17 with the Crow web framework and a SQLite database. The page is plain HTML, CSS and JavaScript. I built it to learn how a real backend fits together: a database, business rules, an API, a login, and a page that talks to it.

## What it does

- Shows every room with its capacity, how many beds are taken, and whether it is full
- Shows all students and the room each one lives in
- Warden login (everyone else can only look)
- The warden can allot a room, vacate a room, and add a student
- The warden can add a room (hostel, room number, number of beds, optional description) and the description shows on the room list
- Batch actions: allot several students to one room, vacate several students, or empty a whole room. A batch is all-or-nothing: if one student breaks a rule, nobody is changed
- Rules the server always enforces:
  - one student, one room at a time
  - boys' hostels take only boys, girls' hostels only girls
  - a room never holds more students than its capacity
  - roll numbers are unique

There is also a terminal menu version (`hostel_cli`) that uses the same rules.

## Tech stack

| Part | What I used |
|------|-------------|
| Language | C++17 |
| Web framework | Crow 1.2.1.2 (with standalone Asio 1.30.2) |
| Database | SQLite |
| Passwords and tokens | OpenSSL (PBKDF2-HMAC-SHA256, random bytes) |
| Page | HTML, CSS, JavaScript (no libraries) |
| Build | CMake |
| Tests | Plain C++ tests run with CTest |
| Docs | Markdown |

## How it works

```
Browser (HTML/CSS/JS)
      |   fetch() with JSON
      v
Crow server        server_main.cpp   routes, cookies, JSON parsing
      |
      v
API handlers       ApiHandlers.cpp   status codes, JSON replies, no web library
      |
      +--> AuthService    Auth.cpp / Password.cpp    login, sessions, hashing
      |
      +--> HostelService  HostelService.cpp          all hostel rules
                |
                v
            Database      Database.cpp    SQLite wrapper (RAII, ? placeholders)
```

The rules live in `HostelService`, in one place, so the terminal menu and the web server both use the same code. The API handlers do not know about Crow, which is why I could test them without starting a server.

Allotting a room runs inside a database transaction: take the write lock, check everything, then insert. That is what stops two people getting the last bed. A batch runs the same checks for every student inside one transaction, so a failure part-way rolls back the students before it.

An older `hostel.db` is upgraded when the program starts (`Setup.cpp` adds the room description column), so existing data is kept.

## Project structure

```
src/
  Database.hpp/.cpp        SQLite wrapper
  Transaction.hpp          begins a transaction, rolls back unless committed
  Setup.hpp/.cpp           opens a database ready to use, upgrades older files
  models.hpp               Student, Room, Allotment
  HostelService.hpp/.cpp   the hostel rules
  Password.hpp/.cpp        password hashing, random values
  Auth.hpp/.cpp            warden login and sessions
  ApiHandlers.hpp/.cpp     API logic (no web library)
  json_out.hpp             turns objects into JSON text
  util.hpp                 small helpers
  server_main.cpp          the Crow web server
  cli_main.cpp             the terminal menu
static/                    index.html, style.css, app.js
tests/                     api_test.cpp, auth_test.cpp, room_test.cpp
scripts/setup_deps.sh      downloads Crow and Asio
schema.sql                 tables and sample data
API.md                     the API with examples
docs/QA.md                 questions and answers about the project
```

## Getting started

Needs Ubuntu (or WSL), a C++17 compiler and CMake 3.16 or newer.

```bash
sudo apt install build-essential cmake git curl libsqlite3-dev libssl-dev
```

Get Crow and Asio (once). Crow needs Asio 1.28 or newer, and older Ubuntu versions ship an older one, so the script downloads pinned versions into `third_party/`:

```bash
bash scripts/setup_deps.sh
```

Build and test:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The first build is slow because Crow is a large header-only library.

Run the web server from the project folder:

```bash
./build/hostel_server hostel.db schema.sql
```

Then open http://localhost:18080.

### Warden login

On the very first start the server creates a warden account and prints a random password once in the terminal. The username is `warden`. Copy the password then, because it is not shown again.

To choose your own password, or to reset a forgotten one, start the server with the password in an environment variable (at least 8 characters):

```bash
HOSTEL_WARDEN_PASSWORD="choose-a-password" ./build/hostel_server hostel.db schema.sql
```

Only a hash of the password is stored in the database.

### Terminal version

```bash
./build/hostel_cli hostel.db schema.sql
```

To start again with fresh sample data, stop the server and delete `hostel.db`.

## API

See [API.md](API.md) for every endpoint with `curl` examples.

## Security notes

- Passwords are hashed with PBKDF2-HMAC-SHA256, 600000 rounds, a random salt each time. The password itself is never stored.
- Login sessions use a random 256-bit token in an `HttpOnly`, `SameSite=Strict` cookie. Sessions end after 4 hours.
- A wrong username and a wrong password give the same reply, and both take the same time.
- Every SQL value is bound with `?` placeholders, so input can't change the query.
- The page puts text on screen with `textContent`, so a student named `<script>` is shown as text and does not run.
- The server checks the login on every change. Hiding the forms in the page is only for looks.

## Tests

Three test programs run with CTest:

- `api_test`: the API logic, every hostel rule, JSON escaping, and SQL injection attempts
- `auth_test`: password hashing, warden account, login, sessions, expiry, and cookies
- `room_test`: adding rooms (bad capacity, duplicates, long or tricky text), batch allot and vacate (all-or-nothing, duplicates, limits), upgrading an old database file, and six connections racing for two beds

The page itself I checked by hand in a browser. There are no automatic tests for the Crow routes or the JavaScript.

## Limits and ideas for later

- There is one warden account and no accounts for students.
- Sessions live in memory, so restarting the server logs everyone out.
- No HTTPS, so the cookie has no `Secure` flag. This is meant for running on localhost.
- No limit on failed login attempts.
- One database connection shared by all requests, guarded by a mutex. Fine for a hostel, not for thousands of users.
- Student accounts, room change requests and fee records would be natural next steps.

## How it was built

I built it in six steps, one commit each:

1. Project setup, the schema and the SQLite wrapper
2. Models and the allotment rules, with transactions and a terminal menu
3. The REST API with Crow, and tests for the API logic
4. The browser page
5. Warden login, sessions, and these docs
6. Adding rooms with descriptions, batch allot and vacate, and more tests
