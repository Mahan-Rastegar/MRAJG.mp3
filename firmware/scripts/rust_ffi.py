# PlatformIO pre-script: build the Rust MRDB reader (crate mrajg-ffi) for the ESP32-S3 and link it.
# Requires the Espressif Rust toolchain:  cargo install espup && espup install   (then `. ~/export-esp.sh`)
import os, subprocess
Import("env")

root = os.path.abspath(os.path.join(env.subst("$PROJECT_DIR"), ".."))
target = "xtensa-esp32s3-none-elf"
subprocess.check_call(
    ["cargo", "+esp", "build", "--release", "-Zbuild-std=core",
     "--target", target, "-p", "mrajg-ffi",
     "--no-default-features", "--features", "panic-handler"],
    cwd=root)
libdir = os.path.join(root, "target", target, "release")
env.Append(LIBPATH=[libdir], LIBS=["mrajg_ffi"])
