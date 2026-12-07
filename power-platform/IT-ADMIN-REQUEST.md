> No longer needed: the dashboard now runs on Power Automate flows (see WEB-HOSTING.md). Send this only if you want to use the Power Pages site again.

# Request for the school Microsoft 365 admin

Subject: Please grant admin consent for the "Portals-AVTF Dashboard Site" app (Power Pages sign-in)

Hi,

I built an equipment check-in dashboard on Power Pages (site: avtfdashboard.powerappsportals.com) in the
Power Platform environment owned by johnsonmk0713@newtonstudents.org. When anyone signs in, Microsoft shows
"Need admin approval" for the app **Portals-AVTF Dashboard Site**, because user consent is turned off in our tenant.

The app only asks for the basic sign-in permissions (sign in and read the signed-in user's profile). It was created
by Power Pages itself and only used by this site.

Please grant tenant-wide admin consent. Either way works:

**Option A (one link, signed in as an admin):**
https://login.microsoftonline.com/22f21f72-e0f7-44fb-aa65-9b25c78b4dcf/adminconsent?client_id=3fcd09a9-adb3-41b2-97f0-1330bb7bc421

**Option B (Entra admin center):**
Identity > Applications > Enterprise applications > search "Portals-AVTF Dashboard Site" (application ID
3fcd09a9-adb3-41b2-97f0-1330bb7bc421) > Permissions > **Grant admin consent for Newton County**.

Thank you!
