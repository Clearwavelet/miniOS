#!/usr/bin/env python3
import os, subprocess, glob

WRAP_CXX = "/tmp/riscv_wrap/riscv64-elf-g++"
WRAP_CC = "/tmp/riscv_wrap/riscv64-elf-gcc"
SRC = "/Users/clearwave/Desktop/miniOS/gcc-port/gcc_src15/libstdc++-v3"
LIBIBERTY = "/Users/clearwave/Desktop/miniOS/gcc-port/gcc_src15/libiberty"
LIBGCC = "/Users/clearwave/Desktop/miniOS/gcc-port/gcc_src15/libgcc"

def find_src(name, roots):
    for r in roots:
        p = os.path.join(r, name + ".cc")
        if os.path.exists(p):
            return p
        p = os.path.join(r, name + ".c")
        if os.path.exists(p):
            return p
    return None

def compile_one(out, src, extra, cwd=None):
    cmd = [WRAP_CXX, "-c"] + extra + ["-o", out, src]
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        print(f"FAIL {out} src={src} extra={extra}")
        print(r.stderr[-2000:])
        return False
    return True

# --- libsupc++ ---
ok = True
for o in sorted(glob.glob("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_supc/*.o")):
    name = os.path.basename(o)[:-2]
    src = os.path.join(SRC, "libsupc++", name + ".cc")
    extra = []
    if name in ("eh_call", "eh_personality"):
        extra = ["-I" + LIBGCC]
    if not compile_one(o, src, extra):
        ok = False

# --- libstd_stub ---
special = {
    "cxa_atexit_stub": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/cxa_atexit_stub.cc", []),
    "demangle": (os.path.join(LIBIBERTY, "cp-demangle.c"), ["-DIN_GLIBCPP_V3"], WRAP_CC),
    "snprintf_lite": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/snprintf_lite.cc", ["-std=c++11"]),
    "string-inst": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/string-inst.cc", ["-std=c++11"]),
    "ctype_members": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/ctype_members_nodup.cc", ["-std=c++11"]),
    "abi0_ctype_members": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/ctype_members_nodup.cc", ["-std=c++11", "-D_GLIBCXX_USE_CXX11_ABI=0"]),
    "cow-string-inst": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/cowdir/cow-string-inst.cc", ["-std=c++11", "-D_GLIBCXX_USE_CXX11_ABI=0"]),
    "cow-wstring-inst": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/wsrc/cow-wstring-inst.cc", ["-std=c++11", "-D_GLIBCXX_USE_CXX11_ABI=0"]),
    "wstring-inst": ("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/wsrc/wstring-inst.cc", ["-std=c++11"]),
    "wlocale-inst": (os.path.join(SRC, "src/c++11/wlocale-inst.cc"), ["-std=c++11"]),
    "ctype_configure_char": (os.path.join(SRC, "config/os/generic/ctype_configure_char.cc"), ["-std=c++11"]),
    "abi0_ctype_configure_char": (os.path.join(SRC, "config/os/generic/ctype_configure_char.cc"), ["-std=gnu++98", "-D_GLIBCXX_USE_CXX11_ABI=0", "-fpermissive"]),
    "abi0_codecvt": (os.path.join(SRC, "src/c++98/codecvt.cc"), ["-std=gnu++98", "-D_GLIBCXX_USE_CXX11_ABI=0"]),
    "abi0_locale": (os.path.join(SRC, "src/c++98/locale.cc"), ["-std=gnu++98", "-D_GLIBCXX_USE_CXX11_ABI=0"]),
}
generic = ["c_locale", "codecvt_members", "collate_members", "messages_members",
           "monetary_members", "numeric_members", "time_members"]
for o in sorted(glob.glob("/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/*.o")):
    name = os.path.basename(o)[:-2]
    if name in special:
        src, extra = special[name][:2]
        cc = special[name][2] if len(special[name]) > 2 else WRAP_CXX
        cwd = "/Users/clearwave/Desktop/miniOS/gcc-port/riscv_stdlib/wsrc" if name == "wlocale-inst" else None
        r = subprocess.run([cc, "-c"] + extra + ["-o", o, src], cwd=cwd, capture_output=True, text=True)
        if r.returncode != 0:
            print(f"FAIL {o} src={src} extra={extra}")
            print(r.stderr[-2000:]); ok = False
        continue
    if name.startswith("gen_"):
        src = os.path.join(SRC, "config/locale/generic", name[4:] + ".cc")
        if not compile_one(o, src, ["-std=c++11"]): ok = False
        continue
    if name.startswith("abi0_"):
        base = name[5:]
        src = os.path.join(SRC, "config/locale/generic", base + ".cc")
        if not compile_one(o, src, ["-std=c++11", "-D_GLIBCXX_USE_CXX11_ABI=0"]): ok = False
        continue
    if name.startswith("cxx11-"):
        src = os.path.join(SRC, "src/c++11", name + ".cc")
        if not compile_one(o, src, ["-std=c++11"]): ok = False
        continue
    if name.startswith("cow-"):
        src = os.path.join(SRC, "src/c++11", name + ".cc")
        if not compile_one(o, src, ["-std=c++11", "-D_GLIBCXX_USE_CXX11_ABI=0"]): ok = False
        continue
    # generic: try src/c++11 then src/c++98
    src11 = os.path.join(SRC, "src/c++11", name + ".cc")
    src98 = os.path.join(SRC, "src/c++98", name + ".cc")
    if os.path.exists(src11):
        if not compile_one(o, src11, ["-std=c++11"]): ok = False
    elif os.path.exists(src98):
        if not compile_one(o, src98, ["-std=gnu++98"]): ok = False
    else:
        print(f"NO SOURCE for {o}"); ok = False

print("ALL OK" if ok else "SOME FAILED")
