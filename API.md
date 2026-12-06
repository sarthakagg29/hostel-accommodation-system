# Hostel API

The server listens on `http://localhost:18080`. Every endpoint returns JSON.

Anyone can read. Changing anything needs a warden login (see below).

| Method | URL | Login needed | What it does |
|--------|-----|--------------|--------------|
| GET | `/api/rooms` | no | All rooms with capacity, occupied beds and free beds |
| GET | `/api/students` | no | All students |
| GET | `/api/allotments` | no | Who lives in which room |
| GET | `/api/me` | no | Whether you are logged in, and as whom |
| POST | `/api/login` | no | Log in as warden |
| POST | `/api/logout` | no | Log out |
| POST | `/api/students` | **warden** | Add a student |
| POST | `/api/allot` | **warden** | Give a student a bed |
| POST | `/api/vacate` | **warden** | Take a student out of their room |

## Logging in

`/api/login` sets a session cookie. The `-c` and `-b` options below make `curl` save the cookie in a file and send it back.

```bash
curl -c cookies.txt -X POST http://localhost:18080/api/login \
  -H "Content-Type: application/json" \
  -d '{"username":"warden","password":"your-password"}'
```

```json
{"loggedIn":true,"username":"warden"}
```

The cookie is `HttpOnly` and `SameSite=Strict`, and it lasts 4 hours. Check who you are:

```bash
curl -b cookies.txt http://localhost:18080/api/me
```

Log out:

```bash
curl -b cookies.txt -c cookies.txt -X POST http://localhost:18080/api/logout
```

## Examples

List rooms (no login):

```bash
curl http://localhost:18080/api/rooms
```

```json
[{"hostel":"Block A","kind":"boys","roomNo":"101","capacity":2,"occupied":0,"freeBeds":2,"full":false}]
```

Add a student (warden):

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/students \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S010","name":"Meera","gender":"F"}'
```

Allot a room (warden):

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/allot \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S001","hostel":"Block A","roomNo":"101"}'
```

Vacate a room (warden):

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/vacate \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S001"}'
```

## Status codes

| Code | Meaning |
|------|---------|
| 200 | Done (lists, vacate, login, logout) |
| 201 | Created (student added, room allotted) |
| 400 | A rule was broken or the request is wrong. The body says why |
| 401 | Not logged in as warden, or wrong username or password |
| 500 | Something unexpected failed on the server |

Error bodies always look like this:

```json
{"error":"Room 101 in Block A is full"}
```

## Rules the server enforces

- A student can hold only one room at a time.
- A boys' hostel takes only M students, a girls' hostel only F students.
- A room cannot take more students than its capacity.
- Roll numbers are unique, and gender must be `M` or `F`.
