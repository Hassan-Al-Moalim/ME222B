/**
 * ME 222 · Book a slot · backend for the course site.
 *
 * Lives in the booking Google Sheet (Extensions > Apps Script). It:
 *   - serves the open slots to the course site (doGet),
 *   - books a slot for a group, one slot per group, with a lock (doPost),
 *   - keeps one Google Calendar event per booked slot, with the professor
 *     invited, whether the booking came from the site or a staff edit.
 *
 * Setup: see apps-script/README.md.
 */

const TZ = 'Asia/Riyadh';
const SLOTS = 'Slots';
const GROUPS = 'Groups';
const FIRST_ROW = 4;               // first slot row, under the 3 header rows
const GUESTS = 'amr.abdelhamid@kaust.edu.sa';
const LOCATION = 'ME 222 arena';
const TITLE = 'ME 222 demo · ';    // every event this script owns starts with this

// Columns (1-based)
const C = { date: 1, start: 2, end: 3, group: 4, status: 5, by: 6, at: 7, event: 8 };

/* ---------------- web app ---------------- */

function doGet() {
  return json_({ ok: true, slots: readSlots_(), groups: readGroups_(), tz: TZ });
}

function doPost(e) {
  let body;
  try { body = JSON.parse(e.postData.contents); } catch (err) { return json_({ ok: false, error: 'Bad request.' }); }
  const row = Number(body.row), group = String(body.group || '').trim(), name = String(body.name || '').trim().slice(0, 80);

  if (!readGroups_().includes(group)) return json_({ ok: false, error: 'Pick your group.' });
  if (name.length < 2) return json_({ ok: false, error: 'Type your name.' });

  const lock = LockService.getScriptLock();
  if (!lock.tryLock(15000)) return json_({ ok: false, error: 'Busy, try again in a few seconds.' });
  try {
    const slots = readSlots_();
    const slot = slots.find(s => s.row === row);
    if (!slot) return json_({ ok: false, error: 'That slot no longer exists.', slots });
    if (slot.group) return json_({ ok: false, error: 'Someone just booked that slot. Pick another.', slots });
    if (slotStart_(slot) < new Date()) return json_({ ok: false, error: 'That slot has already started.', slots });
    const mine = slots.find(s => s.group === group);
    if (mine) return json_({ ok: false, error: group + ' already has ' + mine.label + '. To swap, ask the TA.', slots });

    const sh = sheet_(SLOTS);
    sh.getRange(row, C.group).setValue(group);
    sh.getRange(row, C.by).setValue(name);
    sh.getRange(row, C.at).setValue(new Date());
    SpreadsheetApp.flush();
    syncRow_(sh, row);
    return json_({ ok: true, slots: readSlots_() });
  } finally {
    lock.releaseLock();
  }
}

/* ---------------- staff edits -> calendar ---------------- */

function onOpen() {
  SpreadsheetApp.getUi().createMenu('ME 222')
    .addItem('Sync calendar now', 'syncAll')
    .addToUi();
}

// Installed by setup(). Runs as the owner, so it can use the calendar.
function onEditInstalled(e) {
  const r = e.range, sh = r.getSheet();
  if (sh.getName() !== SLOTS || r.getLastRow() < FIRST_ROW || r.getColumn() > C.group) return;
  const lock = LockService.getScriptLock();
  lock.waitLock(20000);
  try {
    for (let row = Math.max(r.getRow(), FIRST_ROW); row <= r.getLastRow(); row++) syncRow_(sh, row);
  } finally { lock.releaseLock(); }
}

// Installed by setup(). A deleted or inserted row can strand an event, so recheck everything.
function onChangeInstalled(e) {
  if (e && ['REMOVE_ROW', 'INSERT_ROW', 'OTHER'].indexOf(e.changeType) === -1) return;
  syncAll();
}

/** Run once from the editor: installs the triggers and asks for permissions. */
function setup() {
  const ss = SpreadsheetApp.getActive();
  ScriptApp.getProjectTriggers().forEach(t => ScriptApp.deleteTrigger(t));
  ScriptApp.newTrigger('onEditInstalled').forSpreadsheet(ss).onEdit().create();
  ScriptApp.newTrigger('onChangeInstalled').forSpreadsheet(ss).onChange().create();
  syncAll();
}

/** Makes the calendar match the sheet: one event per booked slot, nothing else. */
function syncAll() {
  const lock = LockService.getScriptLock();
  lock.waitLock(30000);
  try {
    const sh = sheet_(SLOTS), last = sh.getLastRow(), keep = {};
    for (let row = FIRST_ROW; row <= last; row++) {
      const id = syncRow_(sh, row);
      if (id) keep[id] = true;
    }
    // Remove events this script made whose row is gone.
    const cal = CalendarApp.getDefaultCalendar();
    const from = new Date(Date.now() - 30 * 864e5), to = new Date(Date.now() + 180 * 864e5);
    cal.getEvents(from, to, { search: 'ME 222 demo' }).forEach(ev => {
      if (ev.getTitle().indexOf(TITLE) === 0 && !keep[ev.getId()]) ev.deleteEvent();
    });
  } finally { lock.releaseLock(); }
}

/* ---------------- helpers ---------------- */

// Creates, moves or deletes the row's event. Returns the event id kept, or ''.
function syncRow_(sh, row) {
  const v = sh.getRange(row, 1, 1, C.event).getValues()[0];
  const d = sh.getRange(row, 1, 1, C.end).getDisplayValues()[0];
  const cal = CalendarApp.getDefaultCalendar();
  const group = String(v[C.group - 1] || '').trim();
  let id = String(v[C.event - 1] || '');
  let ev = null;
  if (id) { try { ev = cal.getEventById(id); } catch (err) { ev = null; } }

  const slot = (v[C.date - 1] instanceof Date) ? { date: v[C.date - 1], start: d[C.start - 1], end: d[C.end - 1] } : null;
  const ok = slot && /^\d{1,2}:\d{2}$/.test(slot.start) && /^\d{1,2}:\d{2}$/.test(slot.end);

  if (!group || !ok) {
    if (ev) ev.deleteEvent();
    if (id) sh.getRange(row, C.event).setValue('');
    if (!group) sh.getRange(row, C.by, 1, 2).clearContent();
    return '';
  }

  const start = slotStart_(slot), end = at_(slot.date, slot.end);
  const title = TITLE + group;
  const desc = 'Final demonstration slot for ' + group + '.' + (v[C.by - 1] ? '\nBooked by ' + v[C.by - 1] + '.' : '');
  if (ev) {
    if (ev.getTitle() !== title) ev.setTitle(title);
    if (ev.getStartTime().getTime() !== start.getTime() || ev.getEndTime().getTime() !== end.getTime()) ev.setTime(start, end);
    ev.setDescription(desc);
  } else {
    ev = cal.createEvent(title, start, end, { location: LOCATION, description: desc, guests: GUESTS, sendInvites: true });
    id = ev.getId();
    sh.getRange(row, C.event).setValue(id);
  }
  return id;
}

function readSlots_() {
  const sh = sheet_(SLOTS), last = sh.getLastRow();
  if (last < FIRST_ROW) return [];
  const n = last - FIRST_ROW + 1;
  const v = sh.getRange(FIRST_ROW, 1, n, C.group).getValues();
  const d = sh.getRange(FIRST_ROW, 1, n, C.group).getDisplayValues();
  const out = [];
  for (let i = 0; i < n; i++) {
    if (!(v[i][0] instanceof Date) || !d[i][1]) continue;
    const s = { row: FIRST_ROW + i, date: Utilities.formatDate(v[i][0], TZ, 'yyyy-MM-dd'),
      start: d[i][1], end: d[i][2], group: String(v[i][3] || '').trim() };
    s.label = Utilities.formatDate(v[i][0], TZ, 'EEE d MMM') + ' ' + s.start;
    s.past = slotStart_({ date: v[i][0], start: s.start }) < new Date();
    out.push(s);
  }
  return out.sort((a, b) => (a.date + a.start).localeCompare(b.date + b.start));
}

function readGroups_() {
  const sh = sheet_(GROUPS), last = sh.getLastRow();
  if (last < 2) return [];
  return sh.getRange(2, 1, last - 1, 1).getValues().map(r => String(r[0]).trim()).filter(Boolean);
}

function slotStart_(s) { return at_(s.date instanceof Date ? s.date : Utilities.parseDate(s.date, TZ, 'yyyy-MM-dd'), s.start); }
function at_(date, hhmm) { return Utilities.parseDate(Utilities.formatDate(date, TZ, 'yyyy-MM-dd') + ' ' + hhmm, TZ, 'yyyy-MM-dd H:mm'); }
function sheet_(name) { return SpreadsheetApp.getActive().getSheetByName(name); }
function json_(o) { return ContentService.createTextOutput(JSON.stringify(o)).setMimeType(ContentService.MimeType.JSON); }
