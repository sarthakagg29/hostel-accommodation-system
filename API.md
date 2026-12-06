# Hostel API

The server listens on `http://localhost:18080`. Every endpoint returns JSON.

| Method | URL | What it does |
|--------|-----|--------------|
| GET | `/api/rooms` | All rooms with capacity, occupied beds and free beds |
| GET | `/api/students` | All students |
| GET | `/api/allotments` | Who lives in which room |
| POST | `/api/students` | Add a student |
| POST | `/api/allot` | Give a student a bed |
| POST | `/api/vacate` | Take a student out of their room |

## Examples

List rooms:

```bash
curl http://localhost:18080/api/rooms
```

```json
[{"hostel":"Block A","kind":"boys","roomNo":"101","capacity":2,"occupied":0,"freeBeds":2,"full":false}]
```

Add a student:

```bash
curl -X POST http://localhost:18080/api/students \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S010","name":"Meera","gender":"F"}'
```

Allot a room:

```bash
curl -X POST http://localhost:18080/api/allot \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S001","hostel":"Block A","roomNo":"101"}'
```

Vacate a room:

```bash
curl -X POST http://localhost:18080/api/vacate \
  -H "Content-Type: application/json" \
  -d '{"rollNo":"S001"}'
```

## Status codes

| Code | Meaning |
|------|---------|
| 200 | Done (lists, vacate) |
| 201 | Created (student added, room allotted) |
| 400 | A rule was broken or the request is wrong. The body says why |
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
