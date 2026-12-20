<div align="center">

<a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/veloq-logo.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/veloq-logo.png)">
  <img src="assets/veloq-logo.png" alt="Veloq Browser Logo" width="108" height="108" />
</a>

<h1>Veloq Browser</h1>

<p><strong>Clarity meets speed.</strong><br />
A native Crystal Glass web browser engineered with real Windows 11 Acrylic translucency, a built-in Rust ad-blocking engine, split-window multitasking, and integrated focus tools — with zero corporate bloat.</p>

<p>
  <a href="#download"><img src="[https://img.shields.io/badge/Windows-10%20%2F%2011%20(x64)-0078D4?style=for-the-badge&logo=windows&logoColor=white](https://img.shields.io/badge/Windows-10%20%2F%2011%20(x64)-0078D4?style=for-the-badge&logo=windows&logoColor=white)" alt="Windows" /></a>
  <a href="#download"><img src="[https://img.shields.io/badge/Android-ARM64-3DDC84?style=for-the-badge&logo=android&logoColor=black](https://img.shields.io/badge/Android-ARM64-3DDC84?style=for-the-badge&logo=android&logoColor=black)" alt="Android" /></a>
  <a href="#download"><img src="[https://img.shields.io/badge/macOS-Apple%20Silicon%20%2F%20Intel-111827?style=for-the-badge&logo=apple&logoColor=white](https://img.shields.io/badge/macOS-Apple%20Silicon%20%2F%20Intel-111827?style=for-the-badge&logo=apple&logoColor=white)" alt="macOS" /></a>
  <a href="#download"><img src="[https://img.shields.io/badge/Linux-x64%20%2F%20AppImage-FCC624?style=for-the-badge&logo=linux&logoColor=black](https://img.shields.io/badge/Linux-x64%20%2F%20AppImage-FCC624?style=for-the-badge&logo=linux&logoColor=black)" alt="Linux" /></a>
</p>

<p>
  <a href="#about">About Veloq</a>
  &nbsp;&bull;&nbsp;
  <a href="#features">Features</a>
  &nbsp;&bull;&nbsp;
  <a href="#themes">Themes</a>
  &nbsp;&bull;&nbsp;
  <a href="#download"><strong>Download</strong></a>
  &nbsp;&bull;&nbsp;
  <a href="#build-from-source">Build from Source</a>
  &nbsp;&bull;&nbsp;
  <a href="#developer">Developer</a>
</p>

<br />

<a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/hero-showcase.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/hero-showcase.png)">
  <img src="assets/hero-showcase.png" alt="Veloq Browser Crystal Glass Hero Showcase" width="96%" />
</a>

<sub><em>Click any image on this page to view it in full-screen high resolution.</em></sub>

</div>

---

<a id="about"></a>
## 🌟 About Veloq Browser

Modern web browsers have become heavy, noisy, and crowded — shipping with built-in crypto wallets, sponsored speed dials, shopping popups, aggressive sign-in nags, or forcing you to stack half a dozen third-party extensions just to browse cleanly.

**Veloq Browser** is built from the ground up on a custom **Chromium (`160.0.8180.0`) C++ + Rust** architecture to bring back a calm, fast, and visually refined desktop browsing experience:

- **100% Native Veloq Identity:** Every surface — from the New Tab page and Settings (`veloq://settings`) to Downloads, History, Extensions, and Search — is cleanly de-branded and unified under Veloq's design language.
- **Native Performance, Zero Bloatware:** Core features like **Rust Shield** (`rust_shield.dll`), **Split Windows**, **Audio Mixer**, **Pomodoro Timer**, and **Zero-Flash rendering** are compiled directly into the browser rather than bolted on as slow extensions.
- **True Glass Aesthetics:** Uses native **Windows 11 DWM Acrylic** compositing so your browser dynamically blends with your desktop while keeping text crisp and readable.
- **Built for Privacy & Focus:** No forced telemetry dashboards, no crypto upsells, no promotional popups — just your tabs, your tools, and the web.

<br />

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/about-veloq.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/about-veloq.png)">
    <img src="assets/about-veloq.png" alt="About Veloq Browser and Clean De-Branded Settings" width="95%" />
  </a>
  <p><sub><strong>About Veloq (<code>veloq://settings/help</code>)</strong> — Clean, de-branded native settings with zero clutter.</sub></p>
</div>

---

<a id="features"></a>
## 🚀 Signature Features

### 1. Split Windows — Side-by-Side Multitasking
Work across two web apps simultaneously inside one clean window without juggling multiple browser frames. Watch a video or read documentation on the left while taking notes, coding, or chatting with AI on the right — with a smooth draggable center divider and independent panels.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-split-view.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-split-view.png)">
    <img src="assets/feature-split-view.png" alt="Veloq Browser Split Windows Feature" width="95%" />
  </a>
</div>

---

### 2. Adaptive Photo & Live Motion Wallpapers
Make the browser truly yours. Upload any **custom photo (JPG, PNG, WebP)** or **live animated video wallpaper (MP4, WebM, GIF)**. Veloq automatically samples your wallpaper's dominant accent colour and light/dark brightness, then harmonizes the frosted glass palette across **New Tab, Settings, Search, and AI Mode**.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-wallpaper.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-wallpaper.png)">
    <img src="assets/feature-wallpaper.png" alt="Veloq Wallpaper and Live Motion Studio" width="95%" />
  </a>
</div>

---

### 3. Built-in Audio Mixer & Pomodoro Focus Timer
Stay in flow without installing third-party productivity extensions:
- **Per-Tab Audio Mixer:** Adjust volume independently for every open tab (e.g., lower background music while keeping a lecture loud), mute any tab in one click, or layer built-in **Focus Ambient Sounds** (*Soft Rain*, *Warm Focus*).
- **Pomodoro Focus Timer:** Launch structured focus sprints (`25m Focus`, `5m Short Break`, `15m Long Break`, or custom timers) straight from your browser workspace.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-audio-pomodoro.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-audio-pomodoro.png)">
    <img src="assets/feature-audio-pomodoro.png" alt="Veloq Built-in Audio Mixer and Pomodoro Timer" width="95%" />
  </a>
</div>

---

### 4. Native Rust Shield (`rust_shield.dll`)
Speed and privacy without Manifest V3 slowdowns. Veloq embeds a compiled **Rust filtering engine** directly alongside the browser core to block intrusive ads, tracking scripts, YouTube pre-rolls, and Search clutter natively — with a live blocked counter right in your workspace.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-shield.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-shield.png)">
    <img src="assets/feature-shield.png" alt="Veloq Native Rust Shield Adblocker" width="95%" />
  </a>
</div>

---

### 5. Unified Veloq AI & Zero-Flash Search
A calm, theme-matched AI workspace (`veloq://ai`) integrated directly into your browser alongside unified Search. Paired with Veloq's **Frame-0 Zero-Flash Engine**, dark-mode Search and AI tabs load smoothly without blinding white page flashes.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-ai-search.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-ai-search.png)">
    <img src="assets/feature-ai-search.png" alt="Veloq Unified AI Workspace" width="95%" />
  </a>
</div>

---

### 6. Redesigned Glass Downloads & History Pages
Internal browser pages shouldn't look like leftovers from 2012. Both **Downloads** and **History** are completely redesigned with Veloq's frosted glass cards, instant search, and smart filters:

- **Glass Downloads Manager (`veloq://veloq-downloads`):** Filter files instantly by *All*, *In Progress*, *Completed*, *Documents*, *Images*, *Videos*, *Archives*, and *Installers* with one-click Open & Folder actions.
- **Glass History Timeline (`veloq://veloq-history`):** Search across visited sites by title or URL, filter by *Today* / *Yesterday*, and delete individual entries cleanly.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-downloads-history.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-downloads-history.png)">
    <img src="assets/feature-downloads-history.png" alt="Veloq Glass Downloads Manager" width="95%" />
  </a>
  <br /><br />
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-history.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-history.png)">
    <img src="assets/feature-history.png" alt="Veloq Glass History Timeline" width="95%" />
  </a>
</div>

---

### 7. Additional Power-User Tools Included Out of the Box

| Power Tool | What It Does |
| :--- | :--- |
| **Selection AI Pill** | Highlight any text on any webpage to send it straight to Veloq AI without leaving your tab. |
| **Link Peek** | Preview links in an instant overlay card before committing to opening a new tab. |
| **Mouse Gestures** | Navigate back, forward, reload, or switch tabs with smooth mouse sweeps. |
| **Slash Snippets** | Type custom short triggers in text inputs to expand reusable templates instantly. |
| **Hover Preconnect** | Pre-warms server connections the moment your cursor hovers over a link for faster loads. |
| **Smart Dark Mode** | Automatically adapts bright websites for comfortable late-night reading. |
| **Full Extension Support** | Compatible with extensions directly from the Extension Store out of the box. |

---

<a id="themes"></a>
## 🎨 4 Signature Themes

Switch the entire browser's atmosphere in one click — every theme flows consistently across tabs, New Tab, Settings, Downloads, History, Search, and AI Mode.

<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/alltheme.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/alltheme.png)">
    <img src="assets/alltheme.png" alt="Veloq Browser 4 Signature Themes Overview" width="95%" />
  </a>
</div>

<br />

#### 💎 Crystal Glass — Live Windows 11 DWM Acrylic
Real translucent glass that dynamically adapts to your desktop wallpaper behind the window.
<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-crystal.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-crystal.png)">
    <img src="assets/theme-crystal.png" alt="Crystal Glass Theme" width="95%" />
  </a>
</div>

<br />

#### 🌸 Velvet Mist — Soft Lavender Frosted Glass
Warm pastel lavender and peach glass tones crafted for calm, all-day focus.
<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-velvet.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-velvet.png)">
    <img src="assets/theme-velvet.png" alt="Velvet Mist Theme" width="95%" />
  </a>
</div>

<br />

#### ❄️ Pure Frost — Crisp Daylight Minimalism
Airy sky-blue light surfaces with sharp typography and high-contrast frosted cards.
<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-frost.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-frost.png)">
    <img src="assets/theme-frost.png" alt="Pure Frost Theme" width="95%" />
  </a>
</div>

<br />

#### 🌑 Obsidian — Deep Midnight Dark Focus
Rich dark obsidian tones tuned for late-night coding, reading, and zero eye strain.
<div align="center">
  <a href="[https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-obsidian.png](https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-obsidian.png)">
    <img src="assets/theme-obsidian.png" alt="Obsidian Dark Theme" width="95%" />
  </a>
</div>

---

## 📊 How Veloq Compares

| Feature | **Veloq Browser** | Chrome | Edge | Brave | Opera |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Full-Window Live Acrylic Glass** | ✅ Yes | ❌ No | ⚠️ Partial (Mica bar) | ❌ No | ❌ No |
| **Split Windows Multitasking** | ✅ Yes | ❌ No | ✅ Yes | ✅ Yes | ⚠️ Partial |
| **Live Video Wallpaper + Auto Theme Sync** | ✅ Yes | ❌ No | ❌ No | ❌ No | ❌ No |
| **Native Rust Adblocker (Zero Bloat)** | ✅ Yes | ❌ No | ⚠️ Basic | ⚠️ With Crypto UI | ⚠️ Sponsored Ads |
| **Built-in Audio Mixer & Pomodoro Timer** | ✅ Yes | ❌ Extension | ❌ No | ❌ No | ❌ No |
| **Frame-0 Zero-Flash Search & AI Skin** | ✅ Yes | ❌ No | ❌ No | ❌ No | ❌ No |
| **Link Peek, Selection AI, Gestures & Snippets** | ✅ Yes | ❌ Extensions | ⚠️ Limited | ❌ No | ⚠️ Partial |

---

<a id="download"></a>
## 📥 Download & Installation

> **Important:** Official Veloq Browser installers are hosted on the GitHub **Releases** page rather than inside the source tree. Prefer compiling it yourself? You can also build **Veloq Browser** directly from the source code using the step-by-step **[Build from Source](#build-from-source)** guide below.

### Platform Availability

| Operating System | Architecture / Format | Current Status | Download |
| :--- | :--- | :--- | :--- |
| **Windows 10 / 11** | 64-bit (`Veloq_Browser_Setup.zip`) | ✅ **Available Now (v1.0)** | **[Direct Download (.zip)](https://github.com/KULDEEPDEV432/Veloq-browser/releases/download/v1.0/Veloq_Browser_Setup.zip)** &bull; **[Releases Page →](https://github.com/KULDEEPDEV432/Veloq-browser/releases)** |
| **Android** | ARM64 (`.apk`) | 🚧 **Coming Soon** | *In Development* |
| **macOS** | Apple Silicon & Intel (`.dmg`) | 🚧 **Coming Soon** | *Planned (Native Vibrancy)* |
| **Linux** | x64 (`.deb` / `.AppImage`) | 🚧 **Coming Soon** | *Planned* |

---

### How to Install on Windows (Step-by-Step)

1. Click **[Direct Download (`Veloq_Browser_Setup.zip`)](https://github.com/KULDEEPDEV432/Veloq-browser/releases/download/v1.0/Veloq_Browser_Setup.zip)** or open the official **[Releases Page](https://github.com/KULDEEPDEV432/Veloq-browser/releases)** and download `Veloq_Browser_Setup.zip` from **v1.0 Assets**.
2. Right-click **`Veloq_Browser_Setup.zip`** and select **Extract All…**
3. Open the extracted folder and run **`Veloq_Browser_Setup.exe`** (`163.56 MB`), then follow the setup wizard.
4. Launch **Veloq Browser** from your Desktop or Start Menu — you can also set it as your default browser right inside `veloq://settings`.

> **Windows SmartScreen Notice:** Because `v1.0` is an independent, unsigned initial release, Windows SmartScreen may show *"Windows protected your PC"* on first launch. Click **More info → Run anyway** after verifying the SHA-256 hash below.

### File Verification (v1.0 — Windows x64)

| Property | Value |
| :--- | :--- |
| **Release Version** | `v1.0` |
| **Download Archive** | `Veloq_Browser_Setup.zip` |
| **Installer Inside ZIP** | `Veloq_Browser_Setup.exe` (`163.56 MB`) |
| **Target OS** | Windows 10 / Windows 11 (64-bit) |
| **Installer SHA-256** | `0B19D9330580CAFB79F165F38FE5FF4AB527BA251A0A73D61A69A81CB30794D7` |

Verify the extracted installer in PowerShell before running:
```powershell
Get-FileHash ".\Veloq_Browser_Setup.exe" -Algorithm SHA256
```

---

<a id="build-from-source"></a>
## 🛠️ Build from Source (Complete Step-by-Step Guide)

Everything required to reproduce the official **Veloq Browser v1.0** Windows build is included directly in this repository:
- `overlay/` — Custom Veloq C++ modules, Crystal Glass DWM Acrylic layer, WebUI pages, and Veloq branding icons
- `patches/` — Clean split Chromium patches (`01-branding-strings.patch`, `02-veloq-core.patch`) pinned to Chromium **`160.0.8180.0`** (`3e6aa27446`)
- `rust_shield/` — Native Rust ad-blocking library (`rust_shield.dll`) + runtime filter lists
- `build/args.gn` — Exact standalone release GN configuration used for the official build
- `scripts/apply_veloq.ps1` — One-click setup script to apply overlay, patches, `args.gn`, filters, and compile `rust_shield.dll`
- `installer/Veloq_Setup.iss` — Inno Setup 6 script to package `Veloq_Browser_Setup.exe`

---

### 1. System & Hardware Requirements

| Resource | Minimum | Recommended |
| :--- | :--- | :--- |
| **Operating System** | Windows 10 (64-bit) | Windows 11 (64-bit) |
| **CPU** | 8-core x64 processor | 12+ cores (faster Ninja builds) |
| **RAM** | 16 GB | 32 GB+ (prevents linker out-of-memory crashes) |
| **Storage** | 120 GB free NTFS space | 150 GB+ free on an NVMe SSD |
| **Internet** | Stable broadband | Fast connection (~30–40 GB initial Chromium sync) |

---

### 2. Required Build Tools & Prerequisites

Install these toolchains before starting:

1. **Git for Windows** — Latest 64-bit build from `git-scm.com` (added to system `PATH`).
2. **Visual Studio 2022 (Community, Professional, or Enterprise)**
   - Select the **Desktop development with C++** workload.
   - Under **Individual Components**, verify **MSVC v143 - VS 2022 C++ x64/x86 build tools** and **Windows 11 SDK (10.0.22621 or newer)** are checked.
   - **Critical Step (Debugging Tools):** Open Windows *Settings → Apps → Installed apps* → find **Windows Software Development Kit** → **Modify → Change** → check **Debugging Tools for Windows**.
3. **Google `depot_tools`** — Extract to `C:\depot_tools` (no spaces in path) and place `C:\depot_tools` at the **top** of your Windows System `PATH`.
4. **Rust & Cargo (`rustup`)** — Install from `rustup.rs` with the default `x86_64-pc-windows-msvc` target.
5. **Inno Setup 6** *(Optional)* — Only needed if you want to package the final `Veloq_Browser_Setup.exe` installer.

---

### 3. Recommended Workspace Layout

Keep paths short and free of spaces on an NTFS drive to avoid Windows `MAX_PATH` errors:

```text
C:\
├── depot_tools\              # Google Chromium build utilities (gn, autoninja, fetch)
├── chromium\
│   └── src\                  # Chromium 160.0.8180.0 source + Veloq overlay & patches
│       └── out\
│           └── VeloqRelease\ # Compiled binaries (veloq.exe, rust_shield.dll, locales)
└── veloq-src\                # Cloned Veloq-browser repository
```

---

### 4. Step-by-Step Build Instructions (Windows x64)

#### Step 1 — Configure Environment & Git Settings
Open **PowerShell** and point Chromium to your local Visual Studio toolchain:

```powershell
$env:DEPOT_TOOLS_WIN_TOOLCHAIN = "0"
$env:Path = "C:\depot_tools;$env:Path"

git config --global core.autocrlf false
git config --global core.filemode false
git config --global core.longpaths true
git config --global branch.autosetuprebase always
```

> **Tip:** Add `DEPOT_TOOLS_WIN_TOOLCHAIN = 0` permanently in Windows *System Properties → Environment Variables* so you don't need to re-enter it in new terminals.

---

#### Step 2 — Fetch Chromium Base Source (`160.0.8180.0`)
Fetch Chromium and check out the exact base commit listed in `patches/CHROMIUM_BASE_COMMIT.txt` (`3e6aa27446`) so all Veloq patches apply cleanly with zero conflicts:

```powershell
# Bootstrap depot_tools (run once)
gclient

# Fetch Chromium source tree
New-Item -ItemType Directory -Path C:\chromium -Force | Out-Null
Set-Location C:\chromium
fetch --nohooks chromium

# Pin to the exact Veloq v1.0 Chromium base commit and sync dependencies
Set-Location C:\chromium\src
git checkout 3e6aa27446
gclient sync --with_branch_heads --with_tags --reset
gclient runhooks
```

---

#### Step 3 — Clone Veloq Repository & Run One-Click Setup Script
Clone this repository and run `scripts\apply_veloq.ps1`. This single command automatically:
1. Copies all `overlay/` files (Veloq C++ modules, WebUI, and branding icons) into `C:\chromium\src`
2. Applies `patches\01-branding-strings.patch` and `patches\02-veloq-core.patch`
3. Copies the exact official `build\args.gn` and `rust_shield\filters\*` into `out\VeloqRelease\`
4. Compiles `rust_shield.dll` via Cargo in release mode and places it in `out\VeloqRelease\`

```powershell
git clone https://github.com/KULDEEPDEV432/Veloq-browser.git C:\veloq-src
Set-Location C:\veloq-src

# Apply overlay, patches, args.gn, filters, and build rust_shield.dll automatically
.\scripts\apply_veloq.ps1 -ChromiumSrc C:\chromium\src
```

<details>
  <summary><strong>Prefer running Step 3 manually? Click to expand manual commands</strong></summary>

  ```powershell
  # 1. Copy overlay files
  Copy-Item C:\veloq-src\overlay\* C:\chromium\src\ -Recurse -Force

  # 2. Apply split patches
  Set-Location C:\chromium\src
  git apply --3way --ignore-space-change C:\veloq-src\patches\01-branding-strings.patch
  git apply --3way --ignore-space-change C:\veloq-src\patches\02-veloq-core.patch

  # 3. Copy exact args.gn & Shield filter lists
  New-Item -ItemType Directory -Path C:\chromium\src\out\VeloqRelease -Force | Out-Null
  Copy-Item C:\veloq-src\build\args.gn C:\chromium\src\out\VeloqRelease\args.gn -Force
  Copy-Item C:\veloq-src\rust_shield\filters\* C:\chromium\src\out\VeloqRelease\ -Force

  # 4. Build native Rust Shield DLL
  Set-Location C:\veloq-src\rust_shield
  cargo build --release
  Copy-Item target\release\rust_shield.dll C:\chromium\src\out\VeloqRelease\ -Force
  ```

</details>

---

#### Step 4 — Generate GN Build Files & Compile Veloq Browser
Generate Ninja files from the copied `build/args.gn` (standalone release, `symbol_level = 0`, `proprietary_codecs = true`, Widevine enabled, zero Google API keys/telemetry) and compile:

```powershell
Set-Location C:\chromium\src

gn gen out\VeloqRelease
autoninja -C out\VeloqRelease chrome
```

> **Build Time:** Expect **1 to 3 hours** for a clean first build depending on CPU cores and NVMe speed. Subsequent incremental rebuilds typically finish in **30 seconds to 3 minutes**.

---

#### Step 5 — Verify Runtime Assets & Launch Veloq Browser
Create the `veloq.exe` entry point, verify all critical binaries and Shield assets are in place, and launch your freshly compiled build:

```powershell
$out = "C:\chromium\src\out\VeloqRelease"
Copy-Item "$out\chrome.exe" "$out\veloq.exe" -Force

# Sanity check for required runtime files
@(
  "veloq.exe",
  "chrome.dll",
  "rust_shield.dll",
  "veloq_filters.txt",
  "veloq_resources.json",
  "veloq_speed_dials.json",
  "locales\en-US.pak"
) | ForEach-Object {
  if (Test-Path "$out\$_") { Write-Host "[OK] $_" -ForegroundColor Green }
  else { Write-Host "[MISSING] $_" -ForegroundColor Red }
}

# Launch Veloq Browser
Start-Process "$out\veloq.exe"
```

---

#### Step 6 — Package Standalone Windows Installer *(Optional)*
Use the included `installer\Veloq_Setup.iss` with **Inno Setup 6** to build a distributable `Veloq_Browser_Setup.exe`:

1. Stage your compiled runtime files (`veloq.exe`, `.dll`, `.pak`, `.bin`, `.dat`, `locales\`, `rust_shield.dll`, `veloq_filters.txt`, `veloq_resources.json`, `veloq_speed_dials.json`) into the staging folder configured in `installer\Veloq_Setup.iss`.
2. Compile the installer and generate its SHA-256 checksum:

```powershell
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" C:\veloq-src\installer\Veloq_Setup.iss
```

---

### 5. Troubleshooting Common Build Issues

<details>
  <summary><strong>Click to view fixes for common Windows Chromium build errors</strong></summary>

  <br />

  | Error / Issue | Cause | Fix |
  | :--- | :--- | :--- |
  | `Exception: No toolchain found` | `depot_tools` trying to use internal Google toolchain | Set `$env:DEPOT_TOOLS_WIN_TOOLCHAIN = "0"` before running `gn gen` and `autoninja`. |
  | `cdb.exe / Debugging Tools not found` | Windows 11 SDK installed without Debugging Tools | Modify Windows 11 SDK in *Apps & Features* and enable **Debugging Tools for Windows**. |
  | Linker crashes / system freezes (`lld-link` OOM) | Too many parallel link jobs on 16 GB RAM | Limit concurrent jobs: `autoninja -C out\VeloqRelease -j 4 chrome` and keep `symbol_level = 0`. |
  | Patch apply conflict on newer Chromium | Checked out a different Chromium version than `160.0.8180.0` | Run `git checkout 3e6aa27446` inside `C:\chromium\src` before running `apply_veloq.ps1`. |
  | `Filename too long` during `git` or `fetch` | Windows 260-char path limit | Run `git config --global core.longpaths true` and enable Long Paths in Windows Registry. |
  | Shield shows `0 blocked` on launch | `rust_shield.dll` or filter files missing next to `veloq.exe` | Ensure `rust_shield.dll`, `veloq_filters.txt`, and `veloq_resources.json` are inside `out\VeloqRelease\`. |
  | Antivirus slows down or locks build files | Windows Defender scanning thousands of `.obj` files | Add `C:\chromium` and `C:\depot_tools` to Windows Security **Exclusions**. |

</details>

---

### 6. Upcoming Multi-OS Build Pipelines

- **Android (`.apk`):** Cross-compiled via WSL2 / Linux (`target_os = "android"`, `target_cpu = "arm64"`) with `rust_shield` compiled to `aarch64-linux-android` (`librust_shield.so`).
- **macOS (`.dmg`):** Built on macOS with Xcode toolchain, native `NSVisualEffectView` vibrancy replacing Windows DWM Acrylic, and `librust_shield.dylib`.
- **Linux (`.deb` / `.AppImage`):** Built on Ubuntu/Linux x64 with `librust_shield.so` and compositor transparency fallback.

---

## 🗺️ Project Roadmap

- [x] **Windows x64 (`v1.0`)** — Crystal Glass Acrylic UI, 4 Signature Themes, Split Windows, Live Video Wallpapers, Native Rust Shield, Audio Mixer, Pomodoro Timer, Veloq AI Mode, Redesigned Downloads & History, Public Source Overlay & Patches, and Production Installer.
- [ ] **Android (`.apk`)** — ARM64 mobile build with Rust Shield (`librust_shield.so`) and Veloq mobile theme layer.
- [ ] **macOS (`.dmg`)** — Apple Silicon & Intel build using native macOS `NSVisualEffectView` vibrancy and `librust_shield.dylib`.
- [ ] **Linux (`.deb` / `.AppImage`)** — Cross-platform desktop build with `librust_shield.so` and compositor transparency support.

---

<a id="developer"></a>
## 👨‍💻 Developer & Community

<div align="center">

### Built & Maintained by **Kuldeep Prajapati**

[![GitHub Profile](https://img.shields.io/badge/GitHub-@KULDEEPDEV432-181717?style=for-the-badge&logo=github)]([https://github.com/KULDEEPDEV432](https://github.com/KULDEEPDEV432))
[![Report a Bug](https://img.shields.io/badge/Issues-Report%20a%20Bug-DC2626?style=for-the-badge&logo=github)](https://github.com/KULDEEPDEV432/Veloq-browser/issues)
[![Releases](https://img.shields.io/badge/Releases-Download%20v1.0-2563EB?style=for-the-badge&logo=github)](https://github.com/KULDEEPDEV432/Veloq-browser/releases)

<p><em>Independent software developer building native desktop applications and privacy-first tools from India.</em></p>

<p>If you like <strong>Veloq Browser</strong>, consider giving this repository a ⭐ <strong>Star</strong> to support upcoming Android, macOS, and Linux releases!</p>

</div>
