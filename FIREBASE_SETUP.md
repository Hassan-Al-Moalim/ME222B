# Firebase setup (staff pages)

The staff **Lab progress** page (`docs/staff/progress/`) saves its data in
Firebase, and all staff pages (that one, `docs/staff/final-demo/` and the
exam grader `docs/staff/grader/`) use Firebase Google sign-in to let only the
staff in. The exam grader only uses sign-in: the exams, key and marks are
processed and autosaved in the grader's own browser, never in Firebase. Neither page is linked from
the student pages.

## 1. Create the project

1. Go to <https://console.firebase.google.com> and sign in with your Google account.
2. **Create a project**, for example `me222-course`. Google Analytics is not needed.

## 2. Turn on Google sign-in

1. **Build → Authentication → Get started.**
2. **Sign-in method → Google → Enable**, pick your support email, **Save**.
3. **Settings → Authorized domains → Add domain:** `hassan-al-moalim.github.io`

## 3. Create the database and its rules

1. **Build → Firestore Database → Create database**, start in **production mode**, pick a location, **Create**.
2. Open the **Rules** tab, replace everything with the contents of
   `ta-private/firestore.rules` (on the TA's PC, not in the repository; it
   lists the staff emails), and **Publish**. `firestore.rules` in the
   repository is the same file with placeholder emails.

## 4. Connect the site

1. **Project settings** (gear icon) **→ Your apps → Web (`</>`)**, register an app
   such as `ME222 site` (no hosting needed).
2. Copy `apiKey`, `authDomain`, `projectId` and `appId` into
   `docs/javascripts/firebase-config.js`, then commit and push. These values are
   not secret; the rules control who can do what.

## 5. Who is staff

The staff are the Google accounts listed in the rules (for example the
instructor's KAUST address). To add or remove someone, edit the list in `ta-private/firestore.rules` and publish it again
in the **Rules** tab. Nothing else needs changing.

## Moving the lab progress you marked on your PC

On the local `lab-progress.html`, press **Export for the site**. On
`/staff/progress/`, press **Import file** and choose that file. Student names and
marks are stored in Firebase, readable only by staff, never in this repository.
