#!/usr/bin/env python3
"""
build_cargo_win64.py – Veloq rust_shield cross-compile helper
==============================================================
Invoked by BUILD.gn's action rule to compile the rust_shield crate for
Windows x64 from a Linux cross-compile host (or natively on Windows).

Usage (GN action forwards these args):
    python3 build_cargo_win64.py \\
        --manifest-dir /path/to/rust_shield \\
        --out-dir      /path/to/rust_shield/out \\
        --target-os    win \\
        --target-cpu   x64

Can also be run standalone for local development:
    python3 build_cargo_win64.py          # auto-detects host/target
    python3 build_cargo_win64.py --check  # cargo check only, no link
"""

from __future__ import annotations

import argparse
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

# ── Rust target triples ───────────────────────────────────────────────────────
TARGET_MAP = {
    ("win",   "x64"):   "x86_64-pc-windows-msvc",
    ("win",   "x86"):   "i686-pc-windows-msvc",
    ("win",   "arm64"): "aarch64-pc-windows-msvc",
    ("linux", "x64"):   "x86_64-unknown-linux-gnu",
    ("mac",   "x64"):   "x86_64-apple-darwin",
    ("mac",   "arm64"): "aarch64-apple-darwin",
}

# Windows SDK staged by xwin (see 01_setup_server_env.sh)
WIN_SDK_DIR = Path(os.environ.get("WIN_SDK_DIR", "/mnt/win_sdk"))


def find_cargo() -> str:
    cargo = shutil.which("cargo")
    if cargo:
        return cargo
    # Try the default rustup install location
    candidate = Path.home() / ".cargo" / "bin" / "cargo"
    if candidate.exists():
        return str(candidate)
    raise FileNotFoundError(
        "cargo not found. Install Rust via https://rustup.rs or run "
        "01_setup_server_env.sh."
    )


def build_env(rust_target: str) -> dict:
    """
    Returns the environment dict for the cargo subprocess.
    For the Windows MSVC cross-compile target on Linux we must point Cargo
    at the xwin-staged SDK so the linker and import libraries can be found.
    """
    env = os.environ.copy()

    # Ensure ~/.cargo/bin is on PATH
    cargo_bin = Path.home() / ".cargo" / "bin"
    env["PATH"] = str(cargo_bin) + os.pathsep + env.get("PATH", "")

    if "windows-msvc" in rust_target and platform.system() == "Linux":
        # xwin layout:  WIN_SDK_DIR/crt/  WIN_SDK_DIR/sdk/
        crt_inc  = WIN_SDK_DIR / "crt" / "include"
        sdk_inc  = WIN_SDK_DIR / "sdk" / "include" / "um"
        sdk_inc2 = WIN_SDK_DIR / "sdk" / "include" / "shared"
        crt_lib  = WIN_SDK_DIR / "crt" / "lib" / "x86_64"
        sdk_lib  = WIN_SDK_DIR / "sdk" / "lib" / "um"    / "x86_64"
        sdk_lib2 = WIN_SDK_DIR / "sdk" / "lib" / "ucrt"  / "x86_64"

        # CARGO_TARGET_<triple_upper>_LINKER tells cargo which linker to use
        triple_upper = rust_target.upper().replace("-", "_")
        # Prefer lld-link from LLVM 17
        lld_link = shutil.which("lld-link-17") or shutil.which("lld-link") or "lld-link"
        env[f"CARGO_TARGET_{triple_upper}_LINKER"] = lld_link

        # CLANG_PATH for the cc crate (used by some adblock-rust deps)
        clang = shutil.which("clang-17") or shutil.which("clang") or "clang"
        env["CC"]  = clang
        env["CXX"] = shutil.which("clang++-17") or shutil.which("clang++") or "clang++"

        # Library search paths injected via RUSTFLAGS
        rustflags = env.get("RUSTFLAGS", "")
        for lib_dir in [crt_lib, sdk_lib, sdk_lib2]:
            if lib_dir.exists():
                rustflags += f" -L {lib_dir}"
        # Include paths for any build.rs that calls cc::Build
        for inc in [crt_inc, sdk_inc, sdk_inc2]:
            if inc.exists():
                env.setdefault("CFLAGS", "")
                env["CFLAGS"] += f" -I{inc}"
        env["RUSTFLAGS"] = rustflags.strip()

        # Tell xwin-aware build scripts where the SDK lives
        env["XWIN_ARCH"]    = "x86_64"
        env["XWIN_SDK_DIR"] = str(WIN_SDK_DIR)

    return env


def run_cargo(
    cargo:     str,
    manifest:  Path,
    out_dir:   Path,
    target:    str,
    check_only: bool,
    verbose:   bool,
) -> int:
    out_dir.mkdir(parents=True, exist_ok=True)

    cmd = [cargo]
    if check_only:
        cmd += ["check"]
    else:
        cmd += ["build", "--release"]

    cmd += [
        "--manifest-path", str(manifest / "Cargo.toml"),
        "--target",        target,
        "--target-dir",    str(out_dir),
    ]

    if verbose:
        cmd.append("--verbose")

    env = build_env(target)

    print(f"[rust_shield] cargo command: {' '.join(cmd)}")
    result = subprocess.run(cmd, env=env)
    return result.returncode


def verify_outputs(out_dir: Path, target: str) -> bool:
    """Check that the expected library artifact was produced."""
    if "windows" in target:
        lib_path = out_dir / target / "release" / "rust_shield.lib"
        # cbindgen also writes the header into src/
        hdr_path = Path(__file__).parent / "src" / "shield_ffi.h"
    else:
        lib_path = out_dir / target / "release" / "librust_shield.a"
        hdr_path = Path(__file__).parent / "src" / "shield_ffi.h"

    ok = True
    for path in [lib_path, hdr_path]:
        exists = path.exists() and path.stat().st_size > 0
        status = "✓" if exists else "✗ MISSING"
        print(f"  [{status}] {path}")
        ok = ok and exists
    return ok


def main() -> int:
    parser = argparse.ArgumentParser(description="Build rust_shield for Veloq Browser")
    parser.add_argument("--manifest-dir", default=str(Path(__file__).parent),
                        help="Path to rust_shield/ directory")
    parser.add_argument("--out-dir",      default=str(Path(__file__).parent / "out"),
                        help="Cargo target-dir (output directory)")
    parser.add_argument("--target-os",    default=None,
                        help="GN target_os: win, linux, mac")
    parser.add_argument("--target-cpu",   default=None,
                        help="GN target_cpu: x64, x86, arm64")
    parser.add_argument("--check",        action="store_true",
                        help="Run cargo check only (no link step)")
    parser.add_argument("--verbose", "-v", action="store_true")
    args = parser.parse_args()

    # Resolve Rust target triple
    if args.target_os and args.target_cpu:
        key = (args.target_os.lower(), args.target_cpu.lower())
        if key not in TARGET_MAP:
            print(f"[rust_shield] ERROR: unsupported target {key}", file=sys.stderr)
            return 1
        rust_target = TARGET_MAP[key]
    else:
        # Native build – use host triple
        result = subprocess.run(
            ["rustc", "--version", "--verbose"],
            capture_output=True, text=True
        )
        for line in result.stdout.splitlines():
            if line.startswith("host:"):
                rust_target = line.split(":", 1)[1].strip()
                break
        else:
            rust_target = "x86_64-unknown-linux-gnu"

    print(f"[rust_shield] Target: {rust_target}")
    print(f"[rust_shield] Manifest: {args.manifest_dir}")
    print(f"[rust_shield] Output: {args.out_dir}")

    cargo = find_cargo()
    manifest = Path(args.manifest_dir)
    out_dir  = Path(args.out_dir)

    rc = run_cargo(
        cargo     = cargo,
        manifest  = manifest,
        out_dir   = out_dir,
        target    = rust_target,
        check_only = args.check,
        verbose   = args.verbose,
    )

    if rc != 0:
        print(f"[rust_shield] cargo {'check' if args.check else 'build'} FAILED (exit {rc})",
              file=sys.stderr)
        return rc

    if not args.check:
        print("[rust_shield] Build succeeded. Verifying outputs…")
        ok = verify_outputs(out_dir, rust_target)
        if not ok:
            print("[rust_shield] ERROR: expected artifacts not found.", file=sys.stderr)
            return 1

    print("[rust_shield] ✅  Done.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
