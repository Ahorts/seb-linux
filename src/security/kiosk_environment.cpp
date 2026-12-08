#include "kiosk_environment.h"
#include <QDebug>

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QGuiApplication>
#include <QStringList>
#include <QtGui/qguiapplication_platform.h>

#include <cerrno>
#include <pwd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <wayland-client-core.h>

#ifndef SEB_KIOSK_COMPOSITOR_PATH
#define SEB_KIOSK_COMPOSITOR_PATH "/usr/lib/safe-exam-browser/seb-kiosk"
#endif

namespace seb::security {
namespace {

KioskVerification fail(const QString &reason)
{
    return KioskVerification{false, reason};
}

// The file and every directory above it must be owned by root and not be
// writable by anyone else, otherwise a user could swap the binary.
bool rootOwnedChain(const QString &path, QString *problem)
{
    QString current = path;
    while (!current.isEmpty()) {
        struct stat info {};
        if (lstat(QFile::encodeName(current).constData(), &info) != 0) {
            *problem = QStringLiteral("%1 cannot be inspected").arg(current);
            return false;
        }
        if (S_ISLNK(info.st_mode)) {
            *problem = QStringLiteral("%1 is a symbolic link").arg(current);
            return false;
        }
        if (info.st_uid != 0 || (info.st_mode & (S_IWGRP | S_IWOTH))) {
            *problem = QStringLiteral("%1 is not owned and exclusively writable by root").arg(current);
            return false;
        }
        if (current == QStringLiteral("/")) break;
        current = QFileInfo(current).absolutePath();
    }
    return true;
}

QByteArray environmentOf(pid_t pid)
{
    QFile file(QStringLiteral("/proc/%1/environ").arg(pid));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool environmentHas(const QByteArray &environ, const QByteArray &name)
{
    for (const QByteArray &entry : environ.split('\0'))
        if (entry.startsWith(name + '=')) return true;
    return false;
}

// Variables that make the dynamic linker, Qt, Chromium or the graphics stack
// load code or resources from somewhere other than the system locations.
QString forbiddenVariable(const QByteArray &environ)
{
    static const QList<QByteArray> forbidden = {
        "LD_PRELOAD", "LD_LIBRARY_PATH", "LD_AUDIT", "GCONV_PATH",
        "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE",
        "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_WAYLAND_CLIENT_BUFFER_INTEGRATION",
        "QTWEBENGINE_CHROMIUM_FLAGS", "QTWEBENGINE_RESOURCES_PATH", "QTWEBENGINEPROCESS_PATH",
        "LIBGL_DRIVERS_PATH", "__EGL_VENDOR_LIBRARY_DIRS", "GBM_BACKENDS_PATH",
        "VK_ICD_FILENAMES", "VK_DRIVER_FILES", "VK_ADD_DRIVER_FILES",
        "VK_LAYER_PATH", "VK_ADD_LAYER_PATH", "VK_INSTANCE_LAYERS", "VK_LOADER_LAYERS_ENABLE",
        "XCURSOR_THEME",
    };
    for (const QByteArray &entry : environ.split('\0')) {
        const QByteArray name = entry.left(entry.indexOf('='));
        if (forbidden.contains(name)) return QString::fromLatin1(name);
        // Selecting a GL vendor is allowed (needed on hybrid graphics), but only
        // among the root-owned system vendor files.
        if (name == "__EGL_VENDOR_LIBRARY_FILENAMES") {
            for (const QByteArray &file : entry.mid(name.size() + 1).split(':'))
                if (!file.startsWith("/usr/share/glvnd/egl_vendor.d/") || file.contains("/../"))
                    return QString::fromLatin1(name);
        }
    }
    return {};
}

bool isTraced(pid_t pid)
{
    QFile file(QStringLiteral("/proc/%1/status").arg(pid));
    if (!file.open(QIODevice::ReadOnly)) return true;
    for (const QByteArray &line : file.readAll().split('\n'))
        if (line.startsWith("TracerPid:")) return line.mid(10).trimmed().toLongLong() != 0;
    return true;
}

}  // namespace

QString kioskCompositorPath()
{
    return QStringLiteral(SEB_KIOSK_COMPOSITOR_PATH);
}

void setKioskWindowCaptureAllowed(bool allowed)
{
    if (qEnvironmentVariable("XDG_CURRENT_DESKTOP") != QLatin1String("sebkiosk")) return;
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString display = qEnvironmentVariable("WAYLAND_DISPLAY");
    if (runtime.isEmpty() || display.isEmpty() || display.contains(QLatin1Char('/'))) return;
    QFile marker(QStringLiteral("%1/seb-kiosk-%2.allow-window-capture").arg(runtime, display));
    if (allowed) {
        if (marker.open(QIODevice::WriteOnly)) marker.close();
    } else if (marker.exists()) {
        marker.remove();
    }
    qInfo() << "Kiosk screen capture" << (allowed ? "shows SEB windows" : "leaves SEB windows out (window guard)");
}

bool startKioskService()
{
    // Only from a desktop session; inside the kiosk or on a console there is nothing to start.
    if (qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") && qEnvironmentVariableIsEmpty("DISPLAY")) return false;
    if (!QFileInfo::exists(QStringLiteral("/usr/lib/systemd/system/seb-kiosk@.service"))) return false;
    const passwd *user = getpwuid(getuid());
    if (!user) return false;
    // The polkit rule lets local users start their own instance without a password.
    QProcess systemctl;
    systemctl.start(QStringLiteral("systemctl"),
                    {QStringLiteral("start"), QStringLiteral("--no-block"),
                     QStringLiteral("seb-kiosk@%1.service").arg(QString::fromLocal8Bit(user->pw_name))});
    if (!systemctl.waitForFinished(120000) || systemctl.exitStatus() != QProcess::NormalExit || systemctl.exitCode() != 0) {
        qWarning() << "Could not start the kiosk service:" << systemctl.readAllStandardError().trimmed();
        return false;
    }
    return true;
}

QString kioskLaunchHint()
{
    return QStringLiteral(
        "Switch to a text console (for example Ctrl+Alt+F3), log in and run:\n\n"
        "    seb-kiosk <exam .seb file or link>\n\n"
        "Running \"seb-kiosk\" without an argument opens the exam you last tried to start.");
}

KioskVerification verifyKioskEnvironment()
{
    if (QGuiApplication::platformName() != QStringLiteral("wayland"))
        return fail(QStringLiteral("Safe Exam Browser is not running on Wayland (platform \"%1\").")
                        .arg(QGuiApplication::platformName()));

    auto *wayland = qGuiApp ? qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>() : nullptr;
    if (!wayland || !wayland->display())
        return fail(QStringLiteral("The Wayland connection could not be inspected."));

    // Ask the kernel who is on the other end of the connection Qt really uses.
    const int fd = wl_display_get_fd(wayland->display());
    struct ucred peer {};
    socklen_t length = sizeof(peer);
    if (fd < 0 || getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &length) != 0 || peer.pid <= 0)
        return fail(QStringLiteral("The Wayland compositor could not be identified."));
    if (peer.uid != getuid())
        return fail(QStringLiteral("The Wayland compositor runs as a different user."));

    const QString expected = kioskCompositorPath();
    const QString actual = QFileInfo(QStringLiteral("/proc/%1/exe").arg(peer.pid)).symLinkTarget();
    if (actual.isEmpty() || actual != QFileInfo(expected).canonicalFilePath())
        return fail(QStringLiteral("The exam is not running inside the Safe Exam Browser kiosk session "
                                   "(compositor: %1).").arg(actual.isEmpty() ? QStringLiteral("unknown") : actual));

    QString problem;
    if (!rootOwnedChain(expected, &problem))
        return fail(QStringLiteral("The kiosk compositor installation is not trustworthy: %1.").arg(problem));

    // seb-kiosk refuses to start nested, but double check its initial environment.
    const QByteArray compositorEnvironment = environmentOf(peer.pid);
    if (compositorEnvironment.isEmpty())
        return fail(QStringLiteral("The kiosk compositor environment could not be inspected."));
    for (const auto &name : {QByteArrayLiteral("WAYLAND_DISPLAY"), QByteArrayLiteral("WAYLAND_SOCKET"),
                             QByteArrayLiteral("DISPLAY")})
        if (environmentHas(compositorEnvironment, name))
            return fail(QStringLiteral("The kiosk compositor is running nested inside another desktop session."));
    // Code injected into the compositor could re-enable capture or input injection.
    if (const QString variable = forbiddenVariable(compositorEnvironment); !variable.isEmpty())
        return fail(QStringLiteral("The kiosk compositor was started with the environment variable %1, "
                                   "which is not allowed in kiosk mode.").arg(variable));
    if (isTraced(peer.pid))
        return fail(QStringLiteral("The kiosk compositor is being debugged or traced."));

    // The environment we were started with must not redirect cursors or load
    // foreign code. /proc/self/environ holds the initial environment, unaffected
    // by variables SEB sets itself later (e.g. QTWEBENGINE_CHROMIUM_FLAGS for the
    // exam's browser settings).
    const QByteArray startEnvironment = environmentOf(getpid());
    if (startEnvironment.isEmpty())
        return fail(QStringLiteral("The process environment could not be inspected."));
    if (!startEnvironment.split('\0').contains(QByteArrayLiteral("XCURSOR_PATH=/usr/share/icons")) ||
        environmentHas(startEnvironment, QByteArrayLiteral("XCURSOR_THEME")))
        return fail(QStringLiteral("The cursor theme environment has been modified."));
    if (const QString variable = forbiddenVariable(startEnvironment); !variable.isEmpty())
        return fail(QStringLiteral("The environment variable %1 is not allowed in kiosk mode.").arg(variable));

    return KioskVerification{true, {}};
}

}  // namespace seb::security
