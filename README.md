# Banner 0.1.0 Preview 4

Banner displays a computer name and one local IPv4 address on the primary desktop.
The background defaults to yellow. Text switches between black and white.
The desktop refreshes every five seconds. An optional renderer checks for changes
every 15 seconds and replaces a 1920×1080 PNG. It uses a dark background and
an inset stripe to reduce cropping. Enabling the image exposes both identifiers
to anyone at the console. VPNs and multiple network adapters can affect the address.

- `src/shared` holds settings, snapshot refresh logic and tests.
- `src/windows` holds the Win32 AppBar, GDI+ renderer, setup and smoke test.
- `src/linux` holds the GTK 3 X11 client, Cairo renderer, XDG startup and systemd files.
- [Original release notes](docs/archive-readme.md) describe the archived tree through
  0.0.5 at c605b6b. The manifest and dist/windows executables belong to those releases.

## Windows x64 Preview 4

Download **Banner-Setup.exe** from **Releases** under `v0.1.0-preview.4`.
If the asset is unavailable, follow the [Windows build instructions](#build-on-windows-x64).

Preview 4 uses Inno Setup and reduces the Windows desktop stripe from 24 to
18 pixels. The lock-screen image dimensions are unchanged. Setup lists **BSJOps**
as the publisher. This preview is unsigned, so Windows may show an unknown
publisher or block installation. Follow your device's security policy.

### Install or upgrade

1. Note your color and close Banner. Uninstall Preview 3 MSI or a previous
   Inno installation through **Installed apps** first. For a script-based install
   from Preview 1 or 2, run the original `.\Setup.ps1 -Action Remove` in elevated
   PowerShell. A portable copy only needs to be closed.
2. Double-click **Banner-Setup.exe** and approve the administrator prompt.
   The desktop shortcut and the lock-screen image service are optional.
   The service writes a PNG containing the hostname and IP address before sign-in.
   [Windows policy](#windows-lock-and-login) controls whether it appears.
3. Launch **Banner** from the final setup page or Start. Banner starts automatically
   on subsequent sign-ins. Right-click the stripe or open **Banner Settings**,
   approve elevation, select a color and click **Apply**.

To uninstall, restore any custom lock-screen policy, close Banner and remove it
through **Installed apps**. Uninstall removes the saved color and generated image.

Compare the SHA-256 of the downloaded file with this value using
`Get-FileHash .\Banner-Setup.exe -Algorithm SHA256`.

```text
0FB8986BBEB8FF3B9E195C06DAA7A6B2F59F2A54707AE0439E49FF41B3F60B8D
```

Settings, PNG generation and the 18-pixel desktop window passed tests on Windows
Server 2025. Full Inno installation, service operation, UAC, lock-screen visibility
and removal still need testing.

## Build on Windows x64

Install Visual Studio with Desktop development with C++, CMake and Inno Setup 7.
Make sure ISCC.exe is discoverable before configuring CMake. From the project root run

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\src\windows\Smoke.ps1 -Executable .\build\Release\Banner.exe
cmake --build build --config Release --target inno
```

The smoke test briefly opens a banner. Close other copies in the session first.
The installer source is `src/windows/Banner.iss`. The build writes
`src/release/installer/Banner-Setup.exe` outside version control.

For a portable preview, run Banner.exe in a writable folder. Its color.txt
can be changed by anyone with write access. Use `Banner.exe --render` to
generate a one-time Banner.png beside the executable.

### Windows lock and login

The optional service generates the file. Windows controls when and where it appears.
On supported Enterprise, Education and Server Desktop Experience installations,
set the computer Personalization policies **Force a specific default lock screen and
logon image** and **Prevent changing lock screen and logon image**.
Use the full local path, typically
`C:\Program Files\EXL-Norwin Banner\Images\Banner.png`. Consider **Show clear logon background**
under System / Logon. Record current policy first and restore it on removal.
Pro needs separate device management verification. Do not assume the same GPO
applies. Server Core has no supported graphical desktop target.

See [Windows edition matrix](https://learn.microsoft.com/windows/configuration/background/)
and [lock screen policies](https://learn.microsoft.com/windows/client-management/mdm/policy-csp-admx-controlpaneldisplay).
Windows may cache the previous image or crop or obscure the stripe. File changes
do not guarantee a live update on a locked screen.

## Debian / Ubuntu with X11 and systemd

Initial Linux target, pending a native build and desktop test. Use a separate Linux checkout.
Build with system GTK 3 and CMake 3.20 or newer.

```sh
sudo apt install build-essential cmake pkg-config libgtk-3-dev dpkg-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
ctest --test-dir build --output-on-failure
cpack --config build/CPackConfig.cmake -B build
sudo apt install ./build/Banner-0.1.0-Linux.deb
sudo install -d -m 755 /etc/banner
echo '#008050' | sudo tee /etc/banner/color.txt
sudo chmod 644 /etc/banner/color.txt
```

Keep /etc/banner and color.txt root-owned. Launch /usr/bin/Banner or sign in
again on an XDG autostart desktop. Check for conflicts with existing top panels.
Native Wayland sessions, GNOME Shell lock screens and GDM are outside this preview.

For optional background generation run

```sh
sudo systemd-sysusers /usr/lib/sysusers.d/banner.conf
sudo systemctl daemon-reload
sudo systemctl enable --now banner-image.service
systemctl status banner-image.service
```

For LightDM GTK Greeter, back up the existing configuration and set
`background=/var/lib/banner/Banner.png` and `user-background=false` under
`[greeter]` in /etc/lightdm/lightdm-gtk-greeter.conf. Test at the next login.
For X11 with i3lock installed, use `i3lock -i /var/lib/banner/Banner.png`
as the lock command. This uses the image available at lock time. Configure idle
locking separately and verify the normal unlock path. Restore greeter and lock
settings before disabling the service with
`sudo systemctl disable --now banner-image.service` and removing the package
with `sudo apt remove banner`. Local settings and generated state may remain.

## Deployment checks

Use a test machine for each edition and desktop. Verify cold boot with no user,
sign-in, lock, password entry, unlock, sign-out, loss of network, IP change,
color changes as administrator and denied writes as a standard user. Check high
DPI, multiple displays, remote sessions, background caching and uninstall.
A generated PNG alone does not establish visibility on the secure screen.
