# Book a slot · backend

The **Book a slot** page on the site is the student front end. The staff
Google Sheet "ME 222 · Book a slot" is the backend. `booking.gs` connects them
and keeps a Google Calendar event for every booked slot, with the professor
invited.

## One-time setup (about 3 minutes)

1. Open the booking sheet, then **Extensions > Apps Script**.
2. Replace everything in `Code.gs` with the contents of `booking.gs`. Save.
3. In the function dropdown pick **setup** and press **Run**. Allow the
   permissions (Sheets and Calendar). This installs the edit triggers.
4. **Deploy > New deployment > Web app.** Execute as: **Me**. Who has
   access: **Anyone**. Deploy and copy the Web app URL.
5. Paste that URL into `API` at the top of `docs/javascripts/booking.js`,
   commit and push.

After you change `booking.gs`, use **Deploy > Manage deployments > Edit >
New version** so the URL stays the same.

## Day to day

- **Add slots:** a new row in the *Slots* tab with Date, Start and End
  (Riyadh time). It shows on the site within 30 seconds.
- **Move a booking:** change the Date or times. The calendar event moves.
- **Swap or cancel:** change or clear the Group. The event updates or is
  deleted.
- **Groups:** edit the *Groups* tab. The site and the dropdown follow it.
- **Anything out of sync:** menu **ME 222 > Sync calendar now**.

Events go on the calendar of whoever ran `setup`, with
amr.abdelhamid@kaust.edu.sa as a guest (`GUESTS` in `booking.gs`).
