// Hostel page. Plain JavaScript, no libraries.
// Everything shown on screen is put in with textContent, never innerHTML,
// so a student named <script>... can't run code on the page.

const state = { rooms: [], students: [], allotments: [], user: null };

// ---------- talking to the server ----------

async function api(path, options) {
  const res = await fetch(path, options);
  let data = null;
  try {
    data = await res.json();
  } catch (e) {
    // the reply had no JSON body
  }
  if (!res.ok) {
    throw new Error((data && data.error) || 'Request failed (' + res.status + ')');
  }
  return data;
}

function post(path, body) {
  return api(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(body),
  });
}

async function load() {
  const [rooms, students, allotments, me] = await Promise.all([
    api('/api/rooms'),
    api('/api/students'),
    api('/api/allotments'),
    api('/api/me'),
  ]);
  state.rooms = rooms;
  state.students = students;
  state.allotments = allotments;
  state.user = me.loggedIn ? me.username : null;
  render();
}

// ---------- small helpers ----------

// make an element: h('td', {class: 'x'}, 'text', otherElement)
function h(tag, props, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props || {})) {
    if (key === 'class') node.className = value;
    else if (key === 'onclick') node.addEventListener('click', value);
    else node.setAttribute(key, value);
  }
  for (const child of children) {
    node.append(child);  // strings become text, never HTML
  }
  return node;
}

function fillBody(tableId, rows, emptyText, columns) {
  const body = document.querySelector('#' + tableId + ' tbody');
  body.replaceChildren();
  if (rows.length === 0) {
    body.append(h('tr', {}, h('td', { class: 'empty', colspan: columns }, emptyText)));
    return;
  }
  rows.forEach((row) => body.append(row));
}

let statusTimer = null;
function showMessage(text, kind) {
  const box = document.getElementById('status');
  box.replaceChildren(h('div', { class: 'msg ' + kind }, text));
  clearTimeout(statusTimer);
  statusTimer = setTimeout(() => box.replaceChildren(), 5000);
}

// which room a student lives in, or undefined
function roomOf(rollNo) {
  return state.allotments.find((a) => a.rollNo === rollNo);
}

// a boys' hostel takes M, a girls' hostel takes F
function accepts(room, gender) {
  return (room.kind === 'boys') === (gender === 'M');
}

// ---------- drawing the page ----------

function render() {
  renderAuth();
  renderRooms();
  renderStudents();
  renderAllotForm();
}

// Show the login box to visitors, and the warden's tools to the warden.
// This is only for looks. The server checks the login on every change,
// so hiding a form here is not what keeps anyone out.
function renderAuth() {
  const loggedIn = state.user !== null;
  document.getElementById('login-card').hidden = loggedIn;
  document.getElementById('allot-card').hidden = !loggedIn;
  document.getElementById('student-card').hidden = !loggedIn;
  document.getElementById('userbar').hidden = !loggedIn;
  document.getElementById('whoami').textContent = state.user || '';
}

function renderRooms() {
  const rows = state.rooms.map((r) => {
    const bar = h('div', { class: 'bar' + (r.full ? ' full' : '') }, h('span', {}));
    bar.firstChild.style.width = (r.capacity ? (r.occupied / r.capacity) * 100 : 0) + '%';
    return h('tr', {},
      h('td', {}, r.hostel),
      h('td', {}, r.roomNo),
      h('td', {}, h('span', { class: 'badge' }, r.kind)),
      h('td', {}, h('div', { class: 'beds' }, bar, r.occupied + ' / ' + r.capacity)),
      h('td', {}, r.full ? h('span', { class: 'full-label' }, 'FULL') : ''));
  });
  fillBody('rooms-table', rows, 'No rooms yet', 5);
}

function renderStudents() {
  const rows = state.students.map((s) => {
    const a = roomOf(s.rollNo);
    const action = a && state.user
      ? h('button', { class: 'small', onclick: () => vacate(s) }, 'Vacate')
      : '';
    return h('tr', {},
      h('td', {}, s.rollNo),
      h('td', {}, s.name),
      h('td', {}, s.gender),
      h('td', {}, a ? a.hostel + ' ' + a.roomNo : '—'),
      h('td', {}, action));
  });
  fillBody('students-table', rows, 'No students yet', 5);
}

function renderAllotForm() {
  const studentSelect = document.getElementById('allot-student');
  const roomSelect = document.getElementById('allot-room');
  const button = document.getElementById('allot-button');
  const hint = document.getElementById('allot-hint');

  // only students who do not have a room yet
  const waiting = state.students.filter((s) => !roomOf(s.rollNo));
  const previous = studentSelect.value;

  studentSelect.replaceChildren();
  waiting.forEach((s) =>
    studentSelect.append(h('option', { value: s.rollNo }, s.rollNo + ' · ' + s.name)));
  if (waiting.some((s) => s.rollNo === previous)) studentSelect.value = previous;

  roomSelect.replaceChildren();
  hint.textContent = '';

  if (waiting.length === 0) {
    roomSelect.append(h('option', { value: '' }, '—'));
    studentSelect.disabled = roomSelect.disabled = button.disabled = true;
    hint.textContent = state.students.length === 0
      ? 'Add a student first.'
      : 'Every student already has a room.';
    return;
  }

  // only rooms that still have space and take this student's gender
  const student = waiting.find((s) => s.rollNo === studentSelect.value);
  const options = [];
  state.rooms.forEach((r, i) => {
    if (!r.full && accepts(r, student.gender)) options.push([i, r]);
  });
  options.forEach(([i, r]) =>
    roomSelect.append(h('option', { value: String(i) },
      r.hostel + ' · ' + r.roomNo + ' · ' + r.freeBeds + ' free')));

  studentSelect.disabled = false;
  roomSelect.disabled = button.disabled = options.length === 0;
  if (options.length === 0) {
    roomSelect.append(h('option', { value: '' }, '—'));
    hint.textContent = 'No free room for this student.';
  }
}

// ---------- actions ----------

async function vacate(student) {
  try {
    await post('/api/vacate', { rollNo: student.rollNo });
    showMessage(student.name + ' left the room.', 'ok');
  } catch (e) {
    showMessage(e.message, 'err');
  }
  await load();
}

document.getElementById('login-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  const passwordBox = document.getElementById('login-password');
  try {
    await post('/api/login', {
      username: document.getElementById('login-username').value,
      password: passwordBox.value,
    });
    showMessage('Logged in.', 'ok');
  } catch (e) {
    showMessage(e.message, 'err');
  }
  passwordBox.value = '';  // never leave the password sitting in the box
  await load();
});

document.getElementById('logout-button').addEventListener('click', async () => {
  try {
    await post('/api/logout', {});
    showMessage('Logged out.', 'ok');
  } catch (e) {
    showMessage(e.message, 'err');
  }
  await load();
});

document.getElementById('allot-student').addEventListener('change', renderAllotForm);

document.getElementById('allot-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  const rollNo = document.getElementById('allot-student').value;
  const room = state.rooms[Number(document.getElementById('allot-room').value)];
  if (!rollNo || !room) return;

  const button = document.getElementById('allot-button');
  button.disabled = true;
  try {
    await post('/api/allot', { rollNo, hostel: room.hostel, roomNo: room.roomNo });
    showMessage('Room ' + room.hostel + ' ' + room.roomNo + ' allotted to ' + rollNo + '.', 'ok');
  } catch (e) {
    showMessage(e.message, 'err');
  }
  await load();
});

document.getElementById('student-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  const form = event.target;
  const body = {
    rollNo: document.getElementById('new-roll').value,
    name: document.getElementById('new-name').value,
    gender: document.getElementById('new-gender').value,
  };
  try {
    await post('/api/students', body);
    showMessage(body.name + ' added.', 'ok');
    form.reset();
  } catch (e) {
    showMessage(e.message, 'err');
  }
  await load();
});

load().catch((e) => showMessage('Could not load data: ' + e.message, 'err'));
