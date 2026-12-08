// Book a slot: staff publish availability, teams book one slot each.
import { connect, GROUPS } from './fb.js';

const root = document.getElementById('booking');
const WHO = ['TA', 'Professor', 'Professor and TA'];
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const today = () => { const d = new Date(); return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0'); };
const dayName = iso => new Date(iso + 'T12:00:00').toLocaleDateString('en-GB', { weekday: 'long', day: 'numeric', month: 'long' });
const toMin = t => { const [h, m] = t.split(':').map(Number); return h * 60 + m; };
const toTime = m => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');

const css = `
.bk-bar{display:flex;flex-wrap:wrap;gap:.6rem 1rem;align-items:center;justify-content:space-between;padding:.8rem 1rem;border:1px solid var(--md-default-fg-color--lightest);border-radius:.6rem;margin:1rem 0}
.bk-bar label{display:flex;gap:.5rem;align-items:center;font-weight:600}
.bk select,.bk input{font:inherit;padding:.35rem .5rem;border:1px solid var(--md-default-fg-color--lighter);border-radius:.4rem;background:var(--md-default-bg-color);color:var(--md-default-fg-color)}
.bk button{font:inherit;cursor:pointer;border-radius:.4rem;padding:.4rem .9rem;border:1px solid var(--md-typeset-a-color);background:var(--md-typeset-a-color);color:#fff;font-weight:700}
.bk button.q{background:none;color:var(--md-typeset-a-color)}
.bk button.link{border:0;background:none;padding:0;color:var(--md-default-fg-color--light);font-weight:400;text-decoration:underline}
.bk button.d{background:#b3261e;border-color:#b3261e;color:#fff}
.bk button:disabled{opacity:.5;cursor:default}
.bk h3{margin:1.6rem 0 .4rem}
.bk-slot{display:grid;grid-template-columns:7.5rem minmax(0,1fr) auto;gap:.3rem 1rem;align-items:center;padding:.6rem .2rem;border-top:1px solid var(--md-default-fg-color--lightest)}
.bk-slot .t{font-weight:700;font-variant-numeric:tabular-nums}
.bk-slot .w{font-size:.85em;color:var(--md-default-fg-color--light)}
.bk-slot .acts{display:flex;gap:.4rem;flex-wrap:wrap;justify-content:flex-end}
.bk-tag{display:inline-block;padding:.05rem .55rem;border-radius:1rem;font-size:.8em;font-weight:700}
.bk-free{background:#1f7f5022;color:#1f7f50}.bk-taken{background:#7e57c222;color:#5e35b1}.bk-mine{background:#f0a23a33;color:#8a5200}
[data-md-color-scheme=slate] .bk-free{color:#4cc28a}[data-md-color-scheme=slate] .bk-taken{color:#b39ddb}[data-md-color-scheme=slate] .bk-mine{color:#f0b45a}
.bk-staff{border:2px dashed var(--md-accent-fg-color);border-radius:.6rem;padding:1rem;margin:1.2rem 0}
.bk-staff .row{display:flex;flex-wrap:wrap;gap:.6rem 1rem;align-items:end}
.bk-staff label{display:grid;gap:.2rem;font-size:.85em;font-weight:600}
.bk-msg{min-height:1.4em;font-weight:600}
.bk-demo{background:#f0a23a22;border-left:4px solid #f0a23a;padding:.6rem .9rem;border-radius:.3rem}
.bk-small{font-size:.8em;color:var(--md-default-fg-color--light)}
@media(max-width:600px){.bk-slot{grid-template-columns:1fr}.bk-slot .acts{justify-content:flex-start}}`;

let store, auth = { user: null, staff: false }, slots = [], confirmId = null, msg = '';
let group = localStorage.getItem('me222.booking.group') || '';

function render() {
  const now = today();
  const list = slots.filter(s => s.date >= now).sort((a, b) => (a.date + a.start).localeCompare(b.date + b.start));
  const mineBy = s => !!group && s.team === group;
  const groupSlot = group && list.find(s => s.team === group);
  let h = `<style>${css}</style><div class="bk">`;
  if (store.demo) h += `<p class="bk-demo"><b>Demo mode.</b> Firebase is not connected yet, so bookings are saved in this browser only and you see the staff tools.</p>`;
  h += `<div class="bk-bar"><label>Your group <select id="bk-group"><option value="">Choose…</option>${GROUPS.map(g => `<option${g === group ? ' selected' : ''}>${g}</option>`).join('')}</select></label>
   ${auth.staff ? `<span>Staff: <b>${esc(auth.user.name)}</b> ${store.demo ? '' : '<button class="q" id="bk-out">Sign out</button>'}</span>` : ''}</div>`;
  h += `<p class="bk-msg" role="status">${esc(msg)}</p>`;
  if (groupSlot) h += `<p><b>${esc(group)}</b> is booked for <b>${esc(dayName(groupSlot.date))}, ${esc(groupSlot.start)}–${esc(groupSlot.end)}</b>${groupSlot.purpose ? ' · ' + esc(groupSlot.purpose) : ''}.</p>`;

  if (auth.staff) h += staffForm();

  if (!list.length) h += `<p>No times are posted yet. Check back soon.</p>`;
  let day = '';
  for (const s of list) {
    if (s.date !== day) { day = s.date; h += `<h3>${esc(dayName(day))}</h3>`; }
    const free = !s.team, mine = mineBy(s);
    let acts = '';
    if (free) {
      if (confirmId === s.id) acts = `<button data-book="${esc(s.id)}">Book for ${esc(group)}</button><button class="q" data-nope>Back</button>`;
      else acts = `<button data-pick="${esc(s.id)}"${group && !groupSlot ? '' : ' disabled'} title="${!group ? 'Choose your group first' : groupSlot ? 'Your group already has a slot' : ''}">Book</button>`;
    } else if (auth.staff) acts = `<button class="q" data-cancel="${esc(s.id)}">Remove booking</button>`;
    if (auth.staff) acts += `<button class="q" data-del="${esc(s.id)}">Delete slot</button>`;
    h += `<div class="bk-slot"><div class="t">${esc(s.start)}–${esc(s.end)}</div>
      <div><span class="bk-tag ${free ? 'bk-free' : mine ? 'bk-mine' : 'bk-taken'}">${free ? 'Free' : esc(s.team)}</span>
      <div class="w">${esc(s.who)}${s.purpose ? ' · ' + esc(s.purpose) : ''}${s.place ? ' · ' + esc(s.place) : ''}</div></div>
      <div class="acts">${acts}</div></div>`;
  }
  if (!store.demo && !auth.staff) h += auth.user
    ? `<p class="bk-small" style="margin-top:2rem">Signed in as ${esc(auth.user.name)}, not a staff account. Staff ID: <code>${esc(auth.user.uid)}</code> <button class="link" id="bk-out">Sign out</button></p>`
    : `<p class="bk-small" style="margin-top:2rem"><button class="link" id="bk-in">Staff sign in</button></p>`;
  root.innerHTML = h + '</div>';
}

function staffForm() {
  const d = sessionStorage.getItem('bk.form'); const f = d ? JSON.parse(d) : { date: today(), from: '13:00', to: '16:00', len: 30, who: 'Professor and TA', purpose: 'Final demonstration', place: 'RISC Lab, Building 5' };
  return `<div class="bk-staff"><b>Add your availability</b> <span class="bk-small">(only staff see this)</span>
   <div class="row" style="margin-top:.6rem">
    <label>Day<input type="date" id="f-date" value="${esc(f.date)}"></label>
    <label>From<input type="time" id="f-from" value="${esc(f.from)}"></label>
    <label>To<input type="time" id="f-to" value="${esc(f.to)}"></label>
    <label>Slot length (min)<input type="number" id="f-len" min="0" step="5" value="${esc(f.len)}" style="width:6rem"></label>
    <label>Who<select id="f-who">${WHO.map(w => `<option${w === f.who ? ' selected' : ''}>${w}</option>`).join('')}</select></label>
    <label>For<input id="f-purpose" value="${esc(f.purpose)}" maxlength="60"></label>
    <label>Where<input id="f-place" value="${esc(f.place)}" maxlength="60"></label>
    <button id="f-add">Add slots</button></div>
   <p class="bk-small" style="margin:.5rem 0 0">Slot length 0 makes one slot for the whole time. Delete a slot with its Delete slot button.</p></div>`;
}

root.addEventListener('change', e => {
  if (e.target.id === 'bk-group') { group = e.target.value; localStorage.setItem('me222.booking.group', group); confirmId = null; msg = ''; render(); }
});
root.addEventListener('click', async e => {
  const b = e.target.closest('button'); if (!b) return;
  try {
    if (b.id === 'bk-in') { msg = ''; await store.signIn(); return; }
    if (b.id === 'bk-out') { await store.signOut(); return; }
    if (b.dataset.pick) { confirmId = b.dataset.pick; msg = ''; render(); return; }
    if (b.hasAttribute('data-nope')) { confirmId = null; render(); return; }
    if (b.dataset.book) { b.disabled = true; await store.book(b.dataset.book, group); confirmId = null; msg = 'Booked. To change it, ask the TA.'; render(); return; }
    if (b.dataset.cancel) {
      if (b.dataset.sure) { await store.cancel(b.dataset.cancel); msg = 'Booking cancelled.'; render(); }
      else { b.dataset.sure = 1; b.textContent = 'Sure? Cancel it'; b.classList.add('d'); }
      return;
    }
    if (b.dataset.del) {
      if (b.dataset.sure) { await store.deleteSlot(b.dataset.del); msg = 'Slot deleted.'; render(); }
      else { b.dataset.sure = 1; b.textContent = 'Sure? Delete'; b.classList.add('d'); }
      return;
    }
    if (b.id === 'f-add') {
      const v = id => document.getElementById(id).value;
      const f = { date: v('f-date'), from: v('f-from'), to: v('f-to'), len: +v('f-len') || 0, who: v('f-who'), purpose: v('f-purpose').trim(), place: v('f-place').trim() };
      sessionStorage.setItem('bk.form', JSON.stringify(f));
      const a = toMin(f.from), z = toMin(f.to);
      if (!f.date || !(z > a)) { msg = 'Check the day and times: "To" must be after "From".'; render(); return; }
      const out = [];
      if (!f.len) out.push({ date: f.date, start: f.from, end: f.to, who: f.who, purpose: f.purpose, place: f.place });
      else for (let m = a; m + f.len <= z; m += f.len) out.push({ date: f.date, start: toTime(m), end: toTime(m + f.len), who: f.who, purpose: f.purpose, place: f.place });
      if (!out.length) { msg = 'The slot length is longer than the time you gave.'; render(); return; }
      await store.addSlots(out); msg = `Added ${out.length} slot${out.length > 1 ? 's' : ''} on ${dayName(f.date)}.`; render();
    }
  } catch (err) {
    msg = err && err.message === 'taken' ? 'Someone just booked that slot. Pick another one.' : 'That did not work: ' + (err && (err.code || err.message) || 'error');
    confirmId = null; render();
  }
});

(async () => {
  try {
    store = await connect();
    if (!store) { root.innerHTML = '<p><b>Booking is not open yet.</b> The times will appear here soon.</p>'; return; }
    store.onAuth(a => { auth = a; render(); });
    store.onSlots(l => { slots = l; render(); }, () => { msg = 'Could not load the slots. Reload the page.'; render(); });
  } catch (e) { root.textContent = 'The booking page could not load. Reload the page.'; }
})();
