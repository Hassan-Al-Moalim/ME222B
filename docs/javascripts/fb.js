// Shared data layer for the Book a slot page and the staff progress page.
// Uses Firebase (Google sign-in + Firestore) when firebase-config.js is filled in,
// otherwise a demo store in this browser so the pages can be tried out.
import { firebaseConfig } from './firebase-config.js';

const CDN = 'https://www.gstatic.com/firebasejs/10.12.2/';
export const configured = !!(firebaseConfig && firebaseConfig.projectId);
export const GROUPS = ['Group 1', 'Group 2', 'Group 3', 'Group 4', 'Group 5'];

const local = ['localhost', '127.0.0.1', ''].includes(location.hostname);

// Returns null on the live site until Firebase is configured (demo mode only runs locally).
export async function connect() {
  if (configured) return firebaseStore();
  return local ? demoStore() : null;
}

async function firebaseStore() {
  const [appMod, authMod, fs] = await Promise.all([
    import(CDN + 'firebase-app.js'), import(CDN + 'firebase-auth.js'), import(CDN + 'firebase-firestore.js')]);
  const app = appMod.initializeApp(firebaseConfig);
  const auth = authMod.getAuth(app), db = fs.getFirestore(app);
  const { collection, doc, onSnapshot, setDoc, updateDoc, deleteDoc, getDoc, writeBatch, serverTimestamp, runTransaction } = fs;
  let state = { user: null, staff: false, ready: false };
  const subs = new Set();
  authMod.onAuthStateChanged(auth, async u => {
    let staff = false;
    // Staff = Firestore lets this account read the progress data; the staff emails live only in the rules.
    if (u) { try { await getDoc(doc(db, 'progress', 'g1')); staff = true; } catch (e) {} }
    state = { user: u ? { uid: u.uid, name: u.email || u.displayName || 'Signed in', email: (u.email || '').toLowerCase(), verified: !!u.emailVerified } : null, staff, ready: true };
    subs.forEach(f => f(state));
  });
  return {
    demo: false,
    onAuth(f) { subs.add(f); if (state.ready) f(state); },
    signIn: () => authMod.signInWithPopup(auth, new authMod.GoogleAuthProvider()),
    signOut: () => authMod.signOut(auth),
    onSlots: (f, err) => onSnapshot(collection(db, 'slots'), s => f(s.docs.map(d => ({ id: d.id, ...d.data() }))), err),
    async addSlots(list) {
      const b = writeBatch(db);
      for (const s of list) b.set(doc(collection(db, 'slots')), { ...s, team: null, bookedBy: null, bookedAt: null });
      await b.commit();
    },
    deleteSlot: id => deleteDoc(doc(db, 'slots', id)),
    book: (id, team) => runTransaction(db, async tx => {
      const ref = doc(db, 'slots', id), snap = await tx.get(ref);
      if (!snap.exists() || snap.data().team) throw new Error('taken');
      tx.update(ref, { team, bookedAt: serverTimestamp() });
    }),
    cancel: id => updateDoc(doc(db, 'slots', id), { team: null, bookedBy: null, bookedAt: null }),
    onProgress: (f, err) => onSnapshot(collection(db, 'progress'), s => { const o = {}; s.docs.forEach(d => o[d.id] = d.data()); f(o); }, err),
    saveProgress: (id, data) => setDoc(doc(db, 'progress', id), data)
  };
}

function demoStore() {
  const K = 'me222.demo.';
  const load = k => { try { return JSON.parse(localStorage.getItem(K + k) || 'null'); } catch (e) { return null; } };
  const keep = (k, v) => localStorage.setItem(K + k, JSON.stringify(v));
  let slots = load('slots') || {}, progress = load('progress') || {};
  const slotSubs = new Set(), progSubs = new Set();
  const emitSlots = () => { keep('slots', slots); const l = Object.entries(slots).map(([id, s]) => ({ id, ...s })); slotSubs.forEach(f => f(l)); };
  const emitProg = () => { keep('progress', progress); progSubs.forEach(f => f(structuredClone(progress))); };
  const user = { uid: 'demo-user', name: 'Demo (this browser only)' };
  return {
    demo: true,
    onAuth(f) { setTimeout(() => f({ user, staff: true, ready: true }), 0); },
    signIn: async () => {}, signOut: async () => {},
    onSlots(f) { slotSubs.add(f); setTimeout(emitSlots, 0); return () => slotSubs.delete(f); },
    async addSlots(list) { for (const s of list) slots['s' + Math.random().toString(36).slice(2, 10)] = { ...s, team: null, bookedBy: null, bookedAt: null }; emitSlots(); },
    async deleteSlot(id) { delete slots[id]; emitSlots(); },
    async book(id, team) { if (!slots[id] || slots[id].team) throw new Error('taken'); Object.assign(slots[id], { team, bookedAt: Date.now() }); emitSlots(); },
    async cancel(id) { if (slots[id]) Object.assign(slots[id], { team: null, bookedBy: null, bookedAt: null }); emitSlots(); },
    onProgress(f) { progSubs.add(f); setTimeout(emitProg, 0); return () => progSubs.delete(f); },
    async saveProgress(id, data) { progress[id] = structuredClone(data); emitProg(); }
  };
}
