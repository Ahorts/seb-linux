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
//   - it exposes no screen capture, input injection or window management
//     protocols, and
//   - it forces the system default cursor theme from /usr/share/icons.
KioskVerification verifyKioskEnvironment();

// Command a user has to run on a text console to start an exam in kiosk mode.
QString kioskLaunchHint();

}  // namespace seb::security
