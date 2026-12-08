# Firebase setup (Book a slot + staff lab progress)

The **Book a slot** page (`docs/booking.md`) and the staff **Lab progress** page
(`docs/staff/progress/`) save their data in Firebase. Until
`docs/javascripts/firebase-config.js` is filled in, both run in demo mode and
save in the browser only.

## 1. Create the project

1. Go to <https://console.firebase.google.com> and sign in with your Google account.
2. **Create a project**, for example `me222-course`. Google Analytics is not needed.

## 2. Turn on Google sign-in

1. **Build → Authentication → Get started.**
2. **Sign-in method → Google → Enable**, pick your support email, **Save**.
3. **Settings → Authorized domains → Add domain:** `hassan-al-moalim.github.io`

## 3. Create the database and its rules

1. **Build → Firestore Database → Create database**, start in **production mode**, pick a location, **Create**.
2. Open the **Rules** tab, replace everything with the contents of `firestore.rules`
   in this repository, and **Publish**.

## 4. Connect the site

1. **Project settings** (gear icon) **→ Your apps → Web (`</>`)**, register an app
   such as `ME222 site` (no hosting needed).
2. Copy `apiKey`, `authDomain`, `projectId` and `appId` into
   `docs/javascripts/firebase-config.js`, then commit and push. These values are
   not secret; the rules control who can do what.

## 5. Give yourself and the professor staff access

1. Open the site's **Book a slot** page, sign in with Google. Below the slots it
   shows *"Teaching staff: … send the TA this ID"* with your user ID. The
   professor does the same and sends you theirs.
2. In **Firestore Database → Data → Start collection**, name it `staff`.
3. Add a document whose **Document ID is the user ID**, with any field, for
   example `name: Hassan`. Add a second one for the professor.
4. Reload the page: you now see **Add your availability**, and
   `/staff/progress/` opens for you.

## Moving the lab progress you marked on your PC

On the local `lab-progress.html`, press **Export for the site**. On
`/staff/progress/`, press **Import file** and choose that file. Student names and
marks are stored in Firebase, readable only by staff, never in this repository.
