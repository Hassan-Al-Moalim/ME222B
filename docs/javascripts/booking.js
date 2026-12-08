/* Book a slot: the course site is the student front end, the staff Google
   Sheet is the backend. Slots, groups and bookings come from the Apps Script
   web app in apps-script/booking.gs. */

(function () {
  "use strict";

  // The Apps Script web app URL (Deploy > Manage deployments > Web app URL).
  var API = "PASTE_WEB_APP_URL_HERE";

  var el, state = { slots: [], groups: [], pick: null };
  var MINE = "me222.group";

  function esc(s) {
    return String(s == null ? "" : s).replace(/[&<>"']/g, function (c) {
      return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c];
    });
  }
  function day(iso) {
    var p = iso.split("-");
    return new Date(+p[0], +p[1] - 1, +p[2]).toLocaleDateString("en-GB", { weekday: "long", day: "numeric", month: "long" });
  }
  function mine() { try { return localStorage.getItem(MINE) || ""; } catch (e) { return ""; } }
  function setMine(g) { try { localStorage.setItem(MINE, g); } catch (e) {} }

  function msg(text, kind) {
    var m = el.querySelector(".bk-msg");
    if (!m) { el.innerHTML = '<p class="bk-msg"></p>'; m = el.querySelector(".bk-msg"); }
    m.className = "bk-msg" + (kind ? " " + kind : "");
    m.textContent = text || "";
  }

  function render() {
    var g = mine();
    var booked = state.slots.filter(function (s) { return s.group && s.group === g; })[0];
    var open = state.slots.filter(function (s) { return !s.group && !s.past; }).length;
    var h = "";

    h += '<div class="bk-bar"><label>Your group <select class="bk-group"><option value="">Choose…</option>' +
      state.groups.map(function (x) { return '<option' + (x === g ? " selected" : "") + ">" + esc(x) + "</option>"; }).join("") +
      "</select></label>";
    if (booked) h += '<span class="pill open">' + esc(g) + " is booked: " + esc(booked.label) + "–" + esc(booked.end) + "</span>";
    else h += '<span class="bk-count">' + open + " open slot" + (open === 1 ? "" : "s") + "</span>";
    h += "</div>";

    if (!state.slots.length) h += '<p class="bk-empty">No slots yet. Check back soon.</p>';

    var byDay = {};
    state.slots.forEach(function (s) { (byDay[s.date] = byDay[s.date] || []).push(s); });
    Object.keys(byDay).sort().forEach(function (d) {
      h += "<h3>" + esc(day(d)) + '</h3><div class="bk-grid">';
      byDay[d].forEach(function (s) {
        var cls = "bk-slot", lbl = "Open", dis = "";
        if (s.group) { cls += s.group === g ? " is-mine" : " is-taken"; lbl = s.group; dis = " disabled"; }
        else if (s.past) { cls += " is-past"; lbl = "Past"; dis = " disabled"; }
        else if (booked) { dis = " disabled"; }
        if (state.pick === s.row) cls += " is-pick";
        h += '<button class="' + cls + '" data-row="' + s.row + '"' + dis + "><b>" + esc(s.start) + "–" + esc(s.end) + "</b><span>" + esc(lbl) + "</span></button>";
      });
      h += "</div>";
    });

    var p = state.slots.filter(function (s) { return s.row === state.pick; })[0];
    h += '<div class="bk-confirm"' + (p && !booked ? "" : " hidden") + ">" +
      "<p>Book <b>" + (p ? esc(p.label) + "–" + esc(p.end) : "") + "</b> for <b>" + esc(g || "your group") + "</b>?</p>" +
      '<label>Your name <input class="bk-name" maxlength="80" autocomplete="name"></label> ' +
      '<button class="md-button md-button--primary bk-go">Book this slot</button> ' +
      '<button class="md-button bk-cancel">Cancel</button></div>';
    h += '<p class="bk-msg" role="status"></p>';

    el.innerHTML = h;
  }

  function load(quiet) {
    if (!quiet) msg("Loading slots…");
    return fetch(API).then(function (r) { return r.json(); }).then(function (d) {
      if (!d.ok) throw new Error(d.error || "error");
      state.slots = d.slots; state.groups = d.groups;
      render();
    }).catch(function () {
      el.innerHTML = '<p class="bk-msg err">Could not load the slots. Refresh the page, or ask the TA.</p>';
    });
  }

  function book() {
    var g = mine(), name = (el.querySelector(".bk-name").value || "").trim();
    if (!g) return msg("Choose your group first.", "err");
    if (name.length < 2) return msg("Type your name.", "err");
    var b = el.querySelector(".bk-go");
    b.disabled = true; b.textContent = "Booking…";
    fetch(API, { method: "POST", body: JSON.stringify({ row: state.pick, group: g, name: name }) })
      .then(function (r) { return r.json(); })
      .then(function (d) {
        if (d.slots) state.slots = d.slots;
        state.pick = null;
        render();
        msg(d.ok ? "Booked. See you there." : d.error, d.ok ? "ok" : "err");
      })
      .catch(function () { b.disabled = false; b.textContent = "Book this slot"; msg("Booking failed. Try again.", "err"); });
  }

  function init() {
    el = document.getElementById("booking");
    if (!el) return;
    if (API.indexOf("http") !== 0) { el.innerHTML = '<p class="bk-empty">Booking opens soon.</p>'; return; }
    el.addEventListener("change", function (e) {
      if (e.target.classList.contains("bk-group")) { setMine(e.target.value); state.pick = null; render(); }
    });
    el.addEventListener("click", function (e) {
      var s = e.target.closest(".bk-slot");
      if (s && !s.disabled) {
        if (!mine()) { msg("Choose your group first.", "err"); return; }
        state.pick = +s.dataset.row; render();
        var n = el.querySelector(".bk-name"); if (n) n.focus();
        return;
      }
      if (e.target.closest(".bk-go")) book();
      if (e.target.closest(".bk-cancel")) { state.pick = null; render(); }
    });
    load();
    setInterval(function () { if (!state.pick && document.visibilityState === "visible") load(true); }, 30000);
  }

  if (document.readyState !== "loading") init();
  else document.addEventListener("DOMContentLoaded", init);
})();
