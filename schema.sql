-- Hostel system schema (SQLite)

CREATE TABLE IF NOT EXISTS hostels (
    id    INTEGER PRIMARY KEY AUTOINCREMENT,
    name  TEXT NOT NULL UNIQUE,
    kind  TEXT NOT NULL CHECK (kind IN ('boys', 'girls'))
);

CREATE TABLE IF NOT EXISTS rooms (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    hostel_id  INTEGER NOT NULL REFERENCES hostels(id),
    room_no    TEXT NOT NULL,
    capacity   INTEGER NOT NULL CHECK (capacity > 0),
    description TEXT NOT NULL DEFAULT '',
    UNIQUE (hostel_id, room_no)
);

CREATE TABLE IF NOT EXISTS students (
    id       INTEGER PRIMARY KEY AUTOINCREMENT,
    roll_no  TEXT NOT NULL UNIQUE,
    name     TEXT NOT NULL,
    gender   TEXT NOT NULL CHECK (gender IN ('M', 'F'))
);

-- One row = one student living in one room.
-- UNIQUE on student_id means a student can hold only one room at a time.
CREATE TABLE IF NOT EXISTS allotments (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    student_id  INTEGER NOT NULL UNIQUE REFERENCES students(id),
    room_id     INTEGER NOT NULL REFERENCES rooms(id),
    allotted_on TEXT NOT NULL DEFAULT (date('now'))
);

-- People who can log in. Only the hash of the password is stored.
-- The warden account is created by the server on first start.
CREATE TABLE IF NOT EXISTS users (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    username      TEXT NOT NULL UNIQUE,
    password_hash TEXT NOT NULL,
    role          TEXT NOT NULL CHECK (role IN ('warden'))
);

-- Sample data so the app has something to show.
-- INSERT OR IGNORE keeps re-runs safe.
INSERT OR IGNORE INTO hostels (name, kind) VALUES ('Block A', 'boys');
INSERT OR IGNORE INTO hostels (name, kind) VALUES ('Block B', 'girls');

INSERT OR IGNORE INTO rooms (hostel_id, room_no, capacity)
    SELECT id, '101', 2 FROM hostels WHERE name = 'Block A';
INSERT OR IGNORE INTO rooms (hostel_id, room_no, capacity)
    SELECT id, '102', 2 FROM hostels WHERE name = 'Block A';
INSERT OR IGNORE INTO rooms (hostel_id, room_no, capacity)
    SELECT id, '201', 3 FROM hostels WHERE name = 'Block B';
INSERT OR IGNORE INTO rooms (hostel_id, room_no, capacity)
    SELECT id, '202', 3 FROM hostels WHERE name = 'Block B';

-- Sample descriptions. Only fills rooms that have none yet, so it also
-- works on a database made before descriptions existed.
UPDATE rooms SET description = 'Ground floor, next to the common room'
    WHERE description = '' AND room_no = '101'
      AND hostel_id = (SELECT id FROM hostels WHERE name = 'Block A');
UPDATE rooms SET description = 'Ground floor, window facing the garden'
    WHERE description = '' AND room_no = '102'
      AND hostel_id = (SELECT id FROM hostels WHERE name = 'Block A');
UPDATE rooms SET description = 'First floor, attached bathroom'
    WHERE description = '' AND room_no = '201'
      AND hostel_id = (SELECT id FROM hostels WHERE name = 'Block B');
UPDATE rooms SET description = 'First floor, corner room with a balcony'
    WHERE description = '' AND room_no = '202'
      AND hostel_id = (SELECT id FROM hostels WHERE name = 'Block B');

INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S001', 'Vishnu',   'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S002', 'Ram',      'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S003', 'Genelia',  'F');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S004', 'Taylor',   'F');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S005', 'Nicholas', 'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S006', 'Shankar',  'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S007', 'Ganesh',   'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S008', 'Shaurya',  'M');
INSERT OR IGNORE INTO students (roll_no, name, gender) VALUES ('S009', 'Reza',     'F');
