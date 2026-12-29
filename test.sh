#!/bin/sh
# test.sh - feed commands to miniOS in QEMU and check key output lines.
# Usage: test.sh [qemu-binary]
QEMU="${1:-qemu-system-riscv64}"
KERNEL=build/kernel.elf

[ -f "$KERNEL" ] || { echo "test: $KERNEL missing - run make first"; exit 1; }

# Feed one character every 2 ms: the NS16550 FIFO is 16 bytes deep and
# QEMU discards whatever overflows, so a burst piped at t=0 loses input
# while the guest is still booting.
OUT=$(python3 - <<'PY' | timeout 15 "$QEMU" -machine virt -display none -serial stdio -monitor none -bios none -kernel "$KERNEL" -m 512M \
	-drive id=drive0,file=build/disk.img,format=raw,if=none -device virtio-blk-device,drive=drive0 2>/dev/null
import sys, time
lines = ["help", "ls", "pwd", "cat readme.txt", "hello.elf", "fact.elf",
         "echo hello world > t.txt", "cat t.txt", "rm t.txt", "bogus"]
time.sleep(0.3)
for ln in lines:
    for ch in ln + "\n":
        sys.stdout.write(ch)
        sys.stdout.flush()
        time.sleep(0.002)
PY
)

# ---- filesystem unit test on the host: kernel/diskfs.c compiled as-is ----
if [ -f tests/ramfs_test.c ]; then
    cc -I kernel -std=gnu11 -O1 -w -o /tmp/miniOS_ramfs_test tests/ramfs_test.c \
        || { echo "FAIL: diskfs host test did not compile"; exit 1; }
    RAMFS_OUT=$(/tmp/miniOS_ramfs_test); ramfs_rc=$?
    rm -f /tmp/miniOS_ramfs_test
    [ $ramfs_rc -ne 0 ] && echo "$RAMFS_OUT"
    OUT="$RAMFS_OUT
$OUT"
fi

fail=0
check() {
    if echo "$OUT" | grep -qF "$1"; then
        echo "  ok   : $1"
    else
        echo "  MISS : $1"
        fail=1
    fi
}

echo "miniOS smoke test:"
check "miniOS - RISC-V toy operating system"
check "Disk filesystem mounted"
check "hello.elf"
check "readme.txt"
check "Hello from a user program!"
check "12! = 479001600"
check "hello world"
check "RAMFS TEST PASS"

if [ $fail -eq 0 ]; then
    echo "ALL PASS"
else
    echo "--- full output ---"
    echo "$OUT"
    exit 1
fi