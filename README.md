# Banner 0.1.0 preview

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

## Download Windows x64 Preview 1

[Download Banner-0.1.0-win64.zip](https://git.bsjhome.com/EXL-Norwin/Banner/releases/download/v0.1.0-preview.1/Banner-0.1.0-win64.zip) · [Release notes](https://git.bsjhome.com/EXL-Norwin/Banner/releases/tag/v0.1.0-preview.1)

1. Extract the ZIP to a writable folder and run `Banner.exe` without installing it.
2. Save `#008050` in a plain text file named `color.txt` beside the executable.
   The desktop stripe should turn green within five seconds.
3. From PowerShell in that folder, run `.\Banner.exe --render` and open
   `Banner.png`. This previews the image without changing Windows settings.

The ZIP includes an optional administrator setup script. See the Windows section
below for installation and separate lock-screen policy configuration.
Desktop startup, settings and PNG generation passed on Windows Server 2025.
Installation and visibility at lock and sign-in still need testing.

To verify the ZIP, run `Get-FileHash .\Banner-0.1.0-win64.zip -Algorithm SHA256`
and compare the result with the published build from commit `4778093`.

```text
0662D6EC574CA151C024EE91F5E1C9E6D855577E3D9F2661C22CEA2EC8F7D2FE
```

## Windows x64

Use Visual Studio with Desktop development with C++ and a compatible CMake.
From the repository root in PowerShell run

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\src\windows\Smoke.ps1 -Executable .\build\Release\Banner.exe
cpack --config build/CPackConfig.cmake -C Release -B build
```

The smoke test briefly opens a banner. Run it with no other Banner in that session.
For a portable preview, extract the ZIP into a writable folder and launch Banner.exe.
Use --render for one adjacent Banner.png. The portable preview uses its own color.txt
and is not a managed installation.

From the extracted ZIP in elevated 64-bit PowerShell run

```powershell
.\Setup.ps1 -Action Install -Color '#FFFF00' -EnableImages
.\Setup.ps1 -Action Color -Color '#008050'
```

Omit -EnableImages to skip the startup task on a new installation. The installer
copies the executable to the protected EXL-Norwin Banner folder under Program Files
and registers desktop startup at the next sign-in. The optional SYSTEM task starts
the renderer immediately and at boot. Use only a trusted package and retain default
Program Files permissions. Administrators set color.txt. Users can still terminate or
cover their own desktop window. For removal first undo image policy, stop desktop
instances in all sessions, then run `.\Setup.ps1 -Action Remove` from the package.
Remove before reinstalling. -WhatIf previews the target without applying changes.

### Windows lock and login

The task generates the file. Windows controls when and where it appears.
On supported Enterprise, Education and Server Desktop Experience installations,
set the computer Personalization policies **Force a specific default lock screen and
logon image** and **Prevent changing lock screen and logon image**.
Use the full local path, typically
`C:\Program Files\EXL-Norwin Banner\Banner.png`. Consider **Show clear logon background**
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
