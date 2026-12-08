<div align="center">
  <img src="assets/icons/safe-exam-browser.png" alt="Safe Exam Browser for Linux logo" width="120" />
</div>

# Safe Exam Browser for Linux

> [!IMPORTANT]
> **This is a fork** of [Jvr2022/seb-linux](https://github.com/Jvr2022/seb-linux)
> that adds what proctored exams needed and upstream doesn't have yet (see
> [upstream issue #41](https://github.com/Jvr2022/seb-linux/issues/41)):
>
> - **Kiosk mode**, **screen capture prevention** and **cursor verification**, through
>   [seb-kiosk](https://github.com/Ahorts/cage/tree/seb-kiosk), a hardened
>   [Cage](https://github.com/cage-kiosk/cage) compositor that runs on its own console
> - **Camera, microphone and screen sharing** for exam pages (proctoring checks)
> - fixes for `sebs://` links and regex URL rules
>
> It was made so a few students could take a university's proctored exams on
> Linux. The changes were written with **AI assistance** and tested on real exams'
> checks, but they have not been audited. Use at your own risk.
>
> **Install** (Ubuntu 26.04, Fedora and Arch tested by building; GNOME, KDE or
> any other desktop):
>
> ```sh
> git clone --recurse-submodules https://github.com/Ahorts/seb-linux.git
> cd seb-linux
> scripts/install-kiosk.sh
> ```
>
> **Take an exam:** open the exam link as usual. If the exam needs kiosk mode,
> the screen switches to the kiosk on its own console with the exam open, and
> back to your desktop (still as you left it) when you finish. To leave the
> kiosk early, press **Ctrl+Alt+Backspace twice** (never SysRq+K).
> From a text console, `seb-kiosk '<exam .seb file or seb(s):// link>'` works too.
> `safe-exam-browser --print-keys <exam>` shows the Config Key and Browser Exam Key.

Hey there! This is a community-driven, native Linux version of
Safe Exam Browser. We built it with Qt 6 to give Linux users
a reliable way to take exams without needing a specific OS.

## What is this?

We're trying to make SEB work great on Linux. This client handles all
the important stuff like `.seb` files and special links (`seb://`, `sebs://`),
so you can just focus on your exam.

### Running Everywhere

Safe Exam Browser has options for QtWebEngine and WebKitGTK.
We've also packaged all of the dependencies inside AppImage files so
Safe Exam Browser for Linux really can run anywhere.

## Getting Started

### Prerequisites

> [!NOTE]  
> RISC-V or ARM AppImages are not (yet) available.
> Feel free to build them yourself or contribute to the
> building workflow.

You'll need the usual Qt 6 development tools. If you're on something like RISC-V
where Qt WebEngine isn't around, make sure you've got `libwebkit2gtk-4.1-dev`
and `libgtk-3-dev` installed so we can use the fallback engine.

### How to Build

Note: This is for binary builds, for AppImage builds you can use
prebuilt images or utilize `./scripts/build-release.sh`, the dependencies should
be installed automatically on debian systems. It is recommended to build inside
of a debian system or a debian container.

For binary builds, it's pretty simple:

```bash
./scripts/build.sh
```

You'll find the binary at `build/bin/safe-exam-browser`.

### Running an Exam

Just point it at your `.seb` file:

```bash
./safe-exam-browser-qt-x86_64.AppImage /path/to/my-exam.seb
```

Or use a link:

```bash
./safe-exam-browser-qt-x86_64.AppImage sebs://exam-link.seb
```

## Troubleshooting & Support

If you run the app and see a message saying
**"Safe Exam Browser is not supported on your device"**,
it means we couldn't find a compatible browser engine on your system.

We want to fix that!
Please [open an issue here](https://github.com/Jvr2022/seb-linux/issues)
with some details about your system and what version of Linux you're using.

## License

This is an open-source project licensed under the `MPL2`.
Check the `LICENSE` file for the legalese.
