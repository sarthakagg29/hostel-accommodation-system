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
| POST | `/api/rooms` | **warden** | Add a room (with an optional description) |
| POST | `/api/allot-batch` | **warden** | Give several students a bed in one room, all or nothing |
| POST | `/api/vacate-batch` | **warden** | Take several students out of their rooms, all or nothing |
| POST | `/api/vacate-room` | **warden** | Take everyone out of one room |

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
[{"hostel":"Block A","kind":"boys","roomNo":"101","capacity":2,"description":"Ground floor, next to the common room","occupied":0,"freeBeds":2,"full":false}]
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

Add a room (warden). `capacity` is a whole number from 1 to 20 sent as text, `description` is optional (up to 200 characters, no line breaks):

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/rooms \
  -H "Content-Type: application/json" \
  -d '{"hostel":"Block A","roomNo":"301","capacity":"3","description":"Second floor, near the stairs"}'
```

Batch actions take `rollNos` as one text with commas, up to 50 students. They are all or nothing: if one student breaks a rule, nobody is changed and the error names the student.

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/allot-batch \
  -H "Content-Type: application/json" \
  -d '{"hostel":"Block A","roomNo":"101","rollNos":"S001,S002"}'
```

```json
{"message":"2 students allotted to Block A 101"}
```

```json
{"error":"Nothing was changed. S005: Room 101 in Block A is full"}
```

```bash
curl -b cookies.txt -X POST http://localhost:18080/api/vacate-batch \
  -H "Content-Type: application/json" \
  -d '{"rollNos":"S001,S002"}'

curl -b cookies.txt -X POST http://localhost:18080/api/vacate-room \
  -H "Content-Type: application/json" \
  -d '{"hostel":"Block A","roomNo":"101"}'
```

## Status codes

| Code | Meaning |
|------|---------|
| 200 | Done (lists, vacate, login, logout) |
| 201 | Created (student added, room added, room allotted) |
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
- A room number is unique inside its hostel. A hostel must already exist before rooms can be added to it.
- A batch is all or nothing, and the same student cannot be listed twice.
