<div align="center">

<a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/veloq-logo.png">
  <img src="assets/veloq-logo.png" alt="Veloq Browser Logo" width="108" height="108" />
</a>

<h1>Veloq Browser</h1>

<p><strong>Clarity meets speed.</strong><br />
A native Crystal Glass web browser engineered with real Windows 11 Acrylic translucency, a built-in Rust ad-blocking engine, split-window multitasking, and integrated focus tools — with zero corporate bloat.</p>

<p>
  <a href="#-download--installation"><img src="https://img.shields.io/badge/Windows-10%20%2F%2011%20(x64)-0078D4?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" /></a>
  <a href="#-download--installation"><img src="https://img.shields.io/badge/Android-ARM64-3DDC84?style=for-the-badge&logo=android&logoColor=black" alt="Android" /></a>
  <a href="#-download--installation"><img src="https://img.shields.io/badge/macOS-Apple%20Silicon%20%2F%20Intel-111827?style=for-the-badge&logo=apple&logoColor=white" alt="macOS" /></a>
  <a href="#-download--installation"><img src="https://img.shields.io/badge/Linux-x64%20%2F%20AppImage-FCC624?style=for-the-badge&logo=linux&logoColor=black" alt="Linux" /></a>
</p>

<p>
  <a href="#-about-veloq-browser">About Veloq</a>
  &nbsp;&bull;&nbsp;
  <a href="#-signature-features">Features</a>
  &nbsp;&bull;&nbsp;
  <a href="#-4-signature-themes">Themes</a>
  &nbsp;&bull;&nbsp;
  <a href="#-download--installation"><strong>Download</strong></a>
  &nbsp;&bull;&nbsp;
  <a href="#%EF%B8%8F-build-from-source-step-by-step-guide">Build from Source</a>
  &nbsp;&bull;&nbsp;
  <a href="#-developer--community">Developer</a>
</p>

<br />

<a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/hero-showcase.png">
  <img src="assets/hero-showcase.png" alt="Veloq Browser Crystal Glass Hero Showcase" width="96%" />
</a>

<sub><em>Click any image on this page to view it in full-screen high resolution.</em></sub>

</div>

---

## 🌟 About Veloq Browser

Modern web browsers have become heavy, noisy, and crowded — shipping with built-in crypto wallets, sponsored speed dials, shopping popups, aggressive sign-in nags, or forcing you to stack half a dozen third-party extensions just to browse cleanly.

**Veloq Browser** is built from the ground up on a custom **Chromium (C++) + Rust** architecture to bring back a calm, fast, and visually refined desktop browsing experience:

- **100% Native Veloq Identity:** Every surface — from the New Tab page and Settings (`veloq://settings`) to Downloads, History, Extensions, and Search — is cleanly de-branded and unified under Veloq's design language.
- **Native Performance, Zero Bloatware:** Core features like **Rust Shield** (`rust_shield.dll`), **Split Windows**, **Audio Mixer**, **Pomodoro Timer**, and **Zero-Flash rendering** are compiled directly into the browser rather than bolted on as slow extensions.
- **True Glass Aesthetics:** Uses native **Windows 11 DWM Acrylic** compositing so your browser dynamically blends with your desktop while keeping text crisp and readable.
- **Built for Privacy & Focus:** No forced telemetry dashboards, no crypto upsells, no promotional popups — just your tabs, your tools, and the web.

<br />

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/about-veloq.png">
    <img src="assets/about-veloq.png" alt="About Veloq Browser and Clean De-Branded Settings" width="95%" />
  </a>
  <p><sub><strong>About Veloq (<code>veloq://settings/help</code>)</strong> — Clean, de-branded native settings with zero clutter.</sub></p>
</div>

---

## 🚀 Signature Features

### 1. Split Windows — Side-by-Side Multitasking
Work across two web apps simultaneously inside one clean window without juggling multiple browser frames. Watch a video or read documentation on the left while taking notes, coding, or chatting with AI on the right — with a smooth draggable center divider and independent panels.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-split-view.png">
    <img src="assets/feature-split-view.png" alt="Veloq Browser Split Windows Feature" width="95%" />
  </a>
</div>

---

### 2. Adaptive Photo & Live Motion Wallpapers
Make the browser truly yours. Upload any **custom photo (JPG, PNG, WebP)** or **live animated video wallpaper (MP4, WebM, GIF)**. Veloq automatically samples your wallpaper's dominant accent colour and light/dark brightness, then harmonizes the frosted glass palette across **New Tab, Settings, Search, and AI Mode**.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-wallpaper.png">
    <img src="assets/feature-wallpaper.png" alt="Veloq Wallpaper and Live Motion Studio" width="95%" />
  </a>
</div>

---

### 3. Built-in Audio Mixer & Pomodoro Focus Timer
Stay in flow without installing third-party productivity extensions:
- **Per-Tab Audio Mixer:** Adjust volume independently for every open tab (e.g., lower background music while keeping a lecture loud), mute any tab in one click, or layer built-in **Focus Ambient Sounds** (*Soft Rain*, *Warm Focus*).
- **Pomodoro Focus Timer:** Launch structured focus sprints (`25m Focus`, `5m Short Break`, `15m Long Break`, or custom timers) straight from your browser workspace.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-audio-pomodoro.png">
    <img src="assets/feature-audio-pomodoro.png" alt="Veloq Built-in Audio Mixer and Pomodoro Timer" width="95%" />
  </a>
</div>

---

### 4. Native Rust Shield (`rust_shield.dll`)
Speed and privacy without Manifest V3 slowdowns. Veloq embeds a compiled **Rust filtering engine** directly alongside the browser core to block intrusive ads, tracking scripts, YouTube pre-rolls, and Search clutter natively — with a live blocked counter right in your workspace.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-shield.png">
    <img src="assets/feature-shield.png" alt="Veloq Native Rust Shield Adblocker" width="95%" />
  </a>
</div>

---

### 5. Unified Veloq AI & Zero-Flash Search
A calm, theme-matched AI workspace (`veloq://ai`) integrated directly into your browser alongside unified Search. Paired with Veloq's **Frame-0 Zero-Flash Engine**, dark-mode Search and AI tabs load smoothly without blinding white page flashes.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-ai-search.png">
    <img src="assets/feature-ai-search.png" alt="Veloq Unified AI Workspace" width="95%" />
  </a>
</div>

---

### 6. Redesigned Glass Downloads & History Pages
Internal browser pages shouldn't look like leftovers from 2012. Both **Downloads** and **History** are completely redesigned with Veloq's frosted glass cards, instant search, and smart filters:

- **Glass Downloads Manager (`veloq://veloq-downloads`):** Filter files instantly by *All*, *In Progress*, *Completed*, *Documents*, *Images*, *Videos*, *Archives*, and *Installers* with one-click Open & Folder actions.
- **Glass History Timeline (`veloq://veloq-history`):** Search across visited sites by title or URL, filter by *Today* / *Yesterday*, and delete individual entries cleanly.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-downloads-history.png">
    <img src="assets/feature-downloads-history.png" alt="Veloq Glass Downloads Manager" width="95%" />
  </a>
  <br /><br />
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/feature-history.png">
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

## 🎨 4 Signature Themes

Switch the entire browser's atmosphere in one click — every theme flows consistently across tabs, New Tab, Settings, Downloads, History, Search, and AI Mode.

<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/alltheme.png">
    <img src="assets/alltheme.png" alt="Veloq Browser 4 Signature Themes Overview" width="95%" />
  </a>
</div>

<br />

#### 💎 Crystal Glass — Live Windows 11 DWM Acrylic
Real translucent glass that dynamically adapts to your desktop wallpaper behind the window.
<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-crystal.png">
    <img src="assets/theme-crystal.png" alt="Crystal Glass Theme" width="95%" />
  </a>
</div>

<br />

#### 🌸 Velvet Mist — Soft Lavender Frosted Glass
Warm pastel lavender and peach glass tones crafted for calm, all-day focus.
<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-velvet.png">
    <img src="assets/theme-velvet.png" alt="Velvet Mist Theme" width="95%" />
  </a>
</div>

<br />

#### ❄️ Pure Frost — Crisp Daylight Minimalism
Airy sky-blue light surfaces with sharp typography and high-contrast frosted cards.
<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-frost.png">
    <img src="assets/theme-frost.png" alt="Pure Frost Theme" width="95%" />
  </a>
</div>

<br />

#### 🌑 Obsidian — Deep Midnight Dark Focus
Rich dark obsidian tones tuned for late-night coding, reading, and zero eye strain.
<div align="center">
  <a href="https://raw.githubusercontent.com/KULDEEPDEV432/Veloq-browser/main/assets/theme-obsidian.png">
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

## 📥 Download & Installation

> **Important:** Official Veloq Browser installers are hosted on the GitHub **Releases** page rather than inside the repository tree.
> > **Important:** Official Veloq Browser installers are hosted on the GitHub **Releases** page rather than inside the repository tree. Prefer building it yourself? You can also compile **Veloq Browser** directly from the source code using the step-by-step **Build from Source** guide below.



---

## 🛠️ Build from Source (Complete Step-by-Step Guide)

This guide walks you through compiling **Veloq Browser** (Chromium C++ core + Crystal Glass UI + Native Rust Shield + Windows Installer) manually from source on a 64-bit Windows machine.

> **Source Overlay Status:** Full Veloq source overlay (`chrome/browser/veloq`, `chrome/renderer/veloq`, `rust_shield` crate, custom `.grd`/`.grdp` strings, and Chromium `.patch` files) is being prepared for public release alongside multi-OS support (Android, macOS, and Linux). Once published in this repository, the exact workflow below reproduces the official `v1.0.0` Windows build.

---

### 1. System & Hardware Requirements

Compiling Chromium from source is resource-intensive. Ensure your machine meets these specifications before starting:

| Resource | Minimum | Recommended |
| :--- | :--- | :--- |
| **Operating System** | Windows 10 (64-bit) | Windows 11 (64-bit) |
| **CPU** | 8-core x64 processor | 12+ cores (faster Ninja builds) |
| **RAM** | 16 GB | 32 GB+ (prevents linker out-of-memory crashes) |
| **Storage** | 120 GB free NTFS space | 150 GB+ free on an NVMe SSD |
| **Internet** | Stable broadband | Fast connection (~30–40 GB initial Chromium sync) |

---

### 2. Required Build Tools & Prerequisites

Install all five toolchains below before downloading any source code:

1. **Git for Windows**
   - Install the latest 64-bit version from `git-scm.com`.
   - Ensure Git is added to your system `PATH`.
2. **Visual Studio 2022 (Community, Professional, or Enterprise)**
   - Open **Visual Studio Installer** → select the **Desktop development with C++** workload.
   - Under **Individual Components**, verify these are checked:
     - **MSVC v143 - VS 2022 C++ x64/x86 build tools (Latest)**
     - **Windows 11 SDK (10.0.22621 or newer)**
   - **Critical Step (Debugging Tools):** Open Windows *Settings → Apps → Installed apps*, find **Windows Software Development Kit**, click **Modify → Change**, and check **Debugging Tools for Windows** (Chromium's build scripts require this).
3. **Google `depot_tools`**
   - Download the `depot_tools` bundle and extract it to `C:\depot_tools` (do not use paths with spaces).
   - Add `C:\depot_tools` to the **top** of your Windows System `PATH` environment variable (above any existing Python or Git entries).
4. **Rust & Cargo (`rustup`)**
   - Install from `rustup.rs` with the default `x86_64-pc-windows-msvc` toolchain.
   - Required to compile Veloq's native ad-blocking library (`rust_shield.dll`).
5. **Inno Setup 6** *(Optional — for installer packaging)*
   - Install from `jrsoftware.org` if you want to package the compiled build into `Veloq_Browser_Setup.exe`.

---

### 3. Recommended Workspace Layout

Keep paths short and free of spaces on an NTFS drive to avoid Windows MAX_PATH errors:

```text
C:\
├── depot_tools\              # Google Chromium build utilities (gn, autoninja, fetch)
├── chromium\
│   └── src\                  # Chromium source tree + Veloq overlay applied
│       └── out\
│           └── VeloqRelease\ # Compiled binaries (veloq.exe, rust_shield.dll, locales)
├── veloq-src\                # Cloned Veloq repository (overlay, patches, rust_shield)
└── Veloq_Release_Build\      # Staging folder & Inno Setup script (Veloq_Setup.iss)
    └── Output\               # Final Veloq_Browser_Setup.exe installer
```

---

### 4. Step-by-Step Build Instructions (Windows x64)

#### Step 1 — Configure Environment & Git Settings
Open **PowerShell** and configure Chromium's local toolchain flag along with Git settings required for large repositories:

```powershell
# Tell Chromium to use your locally installed Visual Studio 2022
$env:DEPOT_TOOLS_WIN_TOOLCHAIN = "0"
$env:Path = "C:\depot_tools;$env:Path"

# Prevent line-ending and long-path issues during Chromium fetch/patching
git config --global core.autocrlf false
git config --global core.filemode false
git config --global core.longpaths true
git config --global branch.autosetuprebase always
```

> **Tip:** To avoid setting `DEPOT_TOOLS_WIN_TOOLCHAIN=0` every time you open PowerShell, add it permanently under Windows *System Properties → Environment Variables*.

---

#### Step 2 — Fetch Chromium Base Source
Initialize `depot_tools` and pull the Chromium source tree into `C:\chromium\src`:

```powershell
# Bootstrap depot_tools (run once)
gclient

# Create workspace and fetch Chromium
New-Item -ItemType Directory -Path C:\chromium -Force | Out-Null
Set-Location C:\chromium

# Use --no-history if you want a smaller, faster download
fetch --nohooks chromium

Set-Location C:\chromium\src
gclient runhooks
```

---

#### Step 3 — Clone Veloq Repository & Apply Overlay / Patches
Clone this repository outside `C:\chromium\src`, then apply Veloq's native C++ modules, Crystal Glass DWM Acrylic layer, WebUI assets, custom branding `.grd`/`.grdp` strings, and Chromium patches:

```powershell
git clone https://github.com/KULDEEPDEV432/Veloq-browser.git C:\veloq-src

# Apply Veloq source overlay (chrome/browser/veloq, chrome/renderer/veloq, theme icons, WebUI)
# Copy overlay directories into C:\chromium\src and apply patches:
Set-Location C:\chromium\src
# git apply C:\veloq-src\patches\*.patch
```

---

#### Step 4 — Compile Native Rust Shield (`rust_shield.dll`)
Build Veloq's standalone Rust filtering library in release mode and copy both the compiled DLL and filter assets into the Veloq output directory:

```powershell
Set-Location C:\veloq-src\rust_shield
cargo build --release

# Prepare release output directory and copy Shield runtime assets
New-Item -ItemType Directory -Path C:\chromium\src\out\VeloqRelease -Force | Out-Null
Copy-Item target\release\rust_shield.dll C:\chromium\src\out\VeloqRelease\ -Force
Copy-Item filters\veloq_filters.txt, filters\veloq_resources.json C:\chromium\src\out\VeloqRelease\ -Force
```

---

#### Step 5 — Configure GN Release Build Arguments
Generate the build configuration in `out\VeloqRelease` with optimized, standalone release flags:

```powershell
Set-Location C:\chromium\src

$gnArgs = @'
is_debug = false
is_component_build = false
is_official_build = false
symbol_level = 0
blink_symbol_level = 0
enable_nacl = false
proprietary_codecs = true
ffmpeg_branding = "Chrome"
use_official_google_api_keys = false
google_api_key = ""
google_default_client_id = ""
google_default_client_secret = ""
'@

New-Item -ItemType Directory -Path out\VeloqRelease -Force | Out-Null
$gnArgs | Set-Content -Path out\VeloqRelease\args.gn -Encoding ASCII

gn gen out\VeloqRelease
```

**What these flags do:**
- `is_debug = false` & `is_component_build = false` — Produces a fast, self-contained release build instead of hundreds of debug DLLs.
- `symbol_level = 0` & `blink_symbol_level = 0` — Dramatically reduces RAM usage, disk footprint, and link times on consumer PCs.
- `proprietary_codecs = true` & `ffmpeg_branding = "Chrome"` — Enables native H.264/AAC/MP4 playback for YouTube, streaming, and Live Motion video wallpapers.
- `use_official_google_api_keys = false` — Removes Google API key build warnings and keeps the binary cleanly de-branded.

---

#### Step 6 — Compile Veloq Browser
Run `autoninja` to compile the browser core, Veloq UI modules, and packed `locales\en-US.pak` resources:

```powershell
Set-Location C:\chromium\src
autoninja -C out\VeloqRelease chrome
```

> **Build Time:** Expect **1 to 3 hours** for a clean first build depending on CPU cores and SSD speed. Subsequent incremental rebuilds (after editing UI, CSS, strings, or C++ files) typically finish in **30 seconds to 3 minutes**.

---

#### Step 7 — Verify & Launch Locally
Once compilation completes, create the `veloq.exe` entry point, verify that all critical Shield & locale assets exist, and launch Veloq Browser:

```powershell
$out = "C:\chromium\src\out\VeloqRelease"
Copy-Item "$out\chrome.exe" "$out\veloq.exe" -Force

# Quick sanity check for required runtime files
@("veloq.exe", "chrome.dll", "rust_shield.dll", "veloq_filters.txt", "veloq_resources.json", "locales\en-US.pak") |
  ForEach-Object {
    if (Test-Path "$out\$_") { Write-Host "[OK] $_" -ForegroundColor Green }
    else { Write-Host "[MISSING] $_" -ForegroundColor Red }
  }

# Launch freshly compiled Veloq Browser
Start-Process "$out\veloq.exe"
```

---

#### Step 8 — Package Standalone Windows Installer (`Veloq_Browser_Setup.exe`)
To distribute your build as a single compressed installer with Start Menu shortcuts, Desktop icon, and Windows Default Browser registry integration:

1. Stage all runtime binaries (`veloq.exe`, `.dll`, `.pak`, `.bin`, `.dat`, `locales\`, `rust_shield.dll`, `veloq_filters.txt`, `veloq_resources.json`, and `veloq.ico`) into `C:\Veloq_Release_Build\stage`.
2. Compile the Inno Setup script (`Veloq_Setup.iss`):

```powershell
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" C:\Veloq_Release_Build\Veloq_Setup.iss

# Generate SHA-256 verification hash for release publishing
$setup = "C:\Veloq_Release_Build\Output\Veloq_Browser_Setup.exe"
Get-FileHash $setup -Algorithm SHA256
```

---

### 5. Troubleshooting Common Build Issues

<details>
  <summary><strong>Click to view fixes for common Windows Chromium build errors</strong></summary>

  <br />

  | Error / Issue | Cause | Fix |
  | :--- | :--- | :--- |
  | `Exception: No toolchain found` | `depot_tools` trying to use internal Google toolchain | Run `$env:DEPOT_TOOLS_WIN_TOOLCHAIN = "0"` before `gn gen` and `autoninja`. |
  | `cdb.exe / Debugging Tools not found` | Windows 11 SDK installed without Debugging Tools | Modify Windows 11 SDK in *Apps & Features* and enable **Debugging Tools for Windows**. |
  | Linker crashes / system freezes (`lld-link` OOM) | Too many parallel link jobs on 16 GB RAM | Limit concurrent jobs: `autoninja -C out\VeloqRelease -j 4 chrome` and keep `symbol_level = 0`. |
  | `Filename too long` during `git` or `fetch` | Windows 260-char path limit | Run `git config --global core.longpaths true` and enable Long Paths in Windows Registry. |
  | Shield shows `0 blocked` on launch | `rust_shield.dll` or filter files missing next to `veloq.exe` | Ensure `rust_shield.dll`, `veloq_filters.txt`, and `veloq_resources.json` are copied directly inside `out\VeloqRelease\`. |
  | Antivirus slows down or locks build files | Windows Defender scanning thousands of `.obj` files | Add `C:\chromium` and `C:\depot_tools` to Windows Security **Exclusions**. |

</details>

---

### 6. Upcoming Multi-OS Build Pipelines

- **Android (`.apk`):** Cross-compiled via WSL2 / Linux (`target_os = "android"`, `target_cpu = "arm64"`) with `rust_shield` compiled to `aarch64-linux-android` (`librust_shield.so`).
- **macOS (`.dmg`):** Built on macOS with Xcode toolchain, native `NSVisualEffectView` vibrancy replacing Windows DWM Acrylic, and `librust_shield.dylib`.
- **Linux (`.deb` / `.AppImage`):** Built on Ubuntu/Linux x64 with `librust_shield.so` and compositor transparency fallback.

### Platform Availability

| Operating System | Architecture / Format | Current Status | Download |
| :--- | :--- | :--- | :--- |
| **Windows 10 / 11** | 64-bit (`Veloq_Browser_Setup.exe`) | ✅ **Available Now (v1.0.0)** | **[Go to Releases Page →](https://github.com/KULDEEPDEV432/Veloq-browser/releases)** |
| **Android** | ARM64 (`.apk`) | 🚧 **Coming Soon** | *In Development* |
| **macOS** | Apple Silicon & Intel (`.dmg`) | 🚧 **Coming Soon** | *Planned (Native Vibrancy)* |
| **Linux** | x64 (`.deb` / `.AppImage`) | 🚧 **Coming Soon** | *Planned* |

---



### How to Install on Windows (Step-by-Step)

1. Open the official **[Veloq Browser Releases Page](https://github.com/KULDEEPDEV432/Veloq-browser/releases)**.
2. Locate the latest release (**`v1.0.0`**) and expand the **Assets** section at the bottom.
3. Click **`Veloq_Browser_Setup.exe`** (`163.56 MB`) to download the official Windows installer.
4. Double-click the downloaded installer and follow the setup wizard.
5. Launch **Veloq Browser** from your Desktop or Start Menu — you can also set it as your default browser right inside `veloq://settings`.

### File Verification (v1.0.0 — Windows x64)

| Property | Value |
| :--- | :--- |
| **File Name** | `Veloq_Browser_Setup.exe` |
| **File Size** | `163.56 MB` |
| **Target OS** | Windows 10 / Windows 11 (64-bit) |
| **SHA-256 Checksum** | `0B19D9330580CAFB79F165F38FE5FF4AB527BA251A0A73D61A69A81CB30794D7` |

Verify your downloaded installer in PowerShell before running:
```powershell
Get-FileHash "$env:USERPROFILE\Downloads\Veloq_Browser_Setup.exe" -Algorithm SHA256

