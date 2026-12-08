#pragma once

#include <QString>

namespace seb::security {

// Result of checking whether this process runs inside the hardened
// seb-kiosk compositor (a locked-down Cage) on its own virtual terminal.
struct KioskVerification
{
    bool verified = false;
    QString reason;  // why verification failed (empty when verified)
};

// Path the trusted kiosk compositor must be installed at (root-owned).
QString kioskCompositorPath();

// Verifies, using the kernel's peer credentials of the Wayland connection Qt
// actually uses, that the compositor is the root-installed seb-kiosk binary
// and that the process environment cannot redirect cursors or inject code.
//
// When verified, the Linux client provides the equivalent of the Windows
// client's "create new desktop" kiosk mode, screen capture prevention and
// cursor verification:
//   - seb-kiosk runs on its own VT with VT switching disabled,
//   - it only accepts SEB and its child processes as clients,
//   - it exposes no input injection or window management protocols, and
//     screen capture only to its screen-sharing portal, with SEB's windows
//     left out unless the exam allows window capture, and
//   - it forces the system default cursor theme from /usr/share/icons.
KioskVerification verifyKioskEnvironment();

// Tells the kiosk compositor whether screen capture (getDisplayMedia of the
// entire screen) may show SEB's windows. Like the Windows client's window guard,
// the kiosk leaves SEB out of the capture unless the exam allows window capture
// ("allowScreenSharing") or uses SEB's own screen proctoring. Does nothing
// outside the kiosk session.
void setKioskWindowCaptureAllowed(bool allowed);

// Starts the exam in the kiosk on its own console (seb-kiosk@<user>.service),
// next to the desktop, which it returns to afterwards. Opens the exam this
// process was started with. Returns false outside a desktop session or if the
// service is not installed or could not be started.
bool startKioskService();

// Command a user has to run on a text console to start an exam in kiosk mode.
QString kioskLaunchHint();

}  // namespace seb::security
