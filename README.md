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

## Windows x64 Preview 3

[Download the MSI installer](https://git.bsjhome.com/EXL-Norwin/Banner/releases/download/v0.1.0-preview.3/Banner-0.1.0-preview.3-x64.msi) · [Release notes](https://git.bsjhome.com/EXL-Norwin/Banner/releases/tag/v0.1.0-preview.3)

1. Close any running portable Banner. If you previously used Setup.ps1 to install
   Preview 1 or 2, first remove that installation with its original removal command
   (`.\Setup.ps1 -Action Remove` from elevated PowerShell). Portable copies need no removal.
2. Double-click the MSI, keep **Desktop banner** selected and approve the administrator prompt.
   The preview is unsigned. Check the SHA-256 before installing.
3. Optionally select **Lock-screen image generator** for local image generation
   before sign-in. It runs as Local Service and writes the hostname and IP to a PNG.
   It does not change Windows lock-screen policy.
4. Open **Banner** from Start to display the stripe immediately. It starts automatically
   at subsequent sign-ins. Right-click it or open **Banner Settings** from Start,
   approve elevation, choose a color and click **Apply**. **Cancel** retains the old color.

The installed color is protected by Program Files permissions. The desktop checks every
five seconds and the optional service checks every 15 seconds. The MSI requires no
PowerShell script. Use Installed Apps to change or uninstall Banner. Restore any
custom image policy before removal. Uninstall removes the saved color and generated image.

For unattended deployment use `msiexec /i Banner-0.1.0-preview.3-x64.msi /qn`
from an elevated process. Append `ADDLOCAL=Desktop,Images` for both features.

SHA-256 of the published MSI

```text
A19A6B81A55B4CBD530A54959B0A228D67BA9EA9BF3F5F0058BB596410A492D3
```

Windows Installer extraction, payload hash checks, desktop startup and PNG rendering
passed on Windows Server 2025. Full installation, UAC, service operation, uninstall
and lock-screen visibility still require testing on a target system.

## Build on Windows x64

Use Visual Studio with Desktop development with C++, CMake and a recent .NET SDK.
These commands are for developers building the installer from source.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\src\windows\Smoke.ps1 -Executable .\build\Release\Banner.exe
dotnet tool install wix --tool-path build/wix --version 5.0.2 --allow-roll-forward
Push-Location build/wix
.\wix.exe extension add WixToolset.UI.wixext/5.0.2
Pop-Location
cmake --build build --config Release --target msi
.\build\wix\wix.exe msi validate build/Banner-0.1.0-preview.3-x64.msi
```

Install the WiX tools once per build directory. The MSI product version is 0.1.0.
Increase it for subsequent major upgrades. The smoke test requires no other Banner
in the current session. Portable builds store color.txt beside Banner.exe and are
writable by anyone with access to that folder. Run `Banner.exe --render` in a writable
folder for a one-time preview image beside the executable.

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
