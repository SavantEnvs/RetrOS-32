#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# RetrOS-32 is a freestanding i386 OS; its top-level Makefile cross-compiles the kernel and cannot run on
# the host. The untrusted-input parsers lib/http.c and lib/lz.c only need a small libc, so they are
# compiled unmodified for the host against mayhem/shim (host libc stand-ins for <libc.h> etc.); the
# repo's own include/ goes last (-idirafter) so its i386 <stdint.h> never shadows the system one.
INC="-I$SRC/mayhem/shim -idirafter $SRC/include"
OBJ="$SRC/mayhem/obj"
mkdir -p "$OBJ"   # *.o is gitignored upstream, so `git clean -ffdX` removes these

# 1) The project's parsers, instrumented, DWARF 3.
# Two object sets: <f>.o carries SanCov (-fsanitize=fuzzer-no-link) for the libFuzzer binary, <f>.plain.o
# is plain for the -standalone reproducer, which has no libFuzzer runtime to resolve the callbacks.
# lz.c reads its 16/32-bit fields through casts at odd offsets (comp_data+5, +7, ...), which UBSan's
# `alignment` check flags on every valid stream (benign on x86, the OS's target): relax only that check,
# only for lz.c; ASan and every other UBSan check stay on and halting.
for f in http lz tar; do
  RELAX=""; [ "$f" = lz ] && RELAX="-fno-sanitize=alignment -DMAYHEM_MALLOC_CAP"
  $CC $SANITIZER_FLAGS $RELAX $DEBUG_FLAGS -O1 $INC -fsanitize=fuzzer-no-link -c "$SRC/lib/$f.c" -o "$OBJ/$f.o"
  $CC $SANITIZER_FLAGS $RELAX $DEBUG_FLAGS -O1 $INC -c "$SRC/lib/$f.c" -o "$OBJ/$f.plain.o"
done
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -c "$SRC/mayhem/tar_mock.c" -o "$OBJ/tar_mock.o"
# Network receive path (net/*.c), unmodified: the kernel headers rely on <sync.h> being included first
# (spinlock_t), and mayhem/shim/net/ethernet.h keeps glibc's <net/ethernet.h> from shadowing the repo's.
NETOBJS=""; NETPLAIN=""
for f in ethernet arp ipv4 udp icmp utils; do
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -include sync.h -fsanitize=fuzzer-no-link -c "$SRC/net/$f.c" -o "$OBJ/net_$f.o"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -include sync.h -c "$SRC/net/$f.c" -o "$OBJ/net_$f.plain.o"
  NETOBJS="$NETOBJS $OBJ/net_$f.o"; NETPLAIN="$NETPLAIN $OBJ/net_$f.plain.o"
done
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -include sync.h -c "$SRC/mayhem/net_mock.c" -o "$OBJ/net_mock.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
build_harness() { # <name> <lib> [extra objs]
  local name="$1" lib="$2"; shift 2
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC $LIB_FUZZING_ENGINE "$SRC/mayhem/fuzz_$name.c" "$OBJ/$lib.o" "$@" "$OBJ/lsan_off.o" -o "/mayhem/fuzz_$name"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC "$SRC/mayhem/fuzz_$name.c" "$OBJ/standalone_main.o" "$OBJ/$lib.plain.o" "$@" "$OBJ/lsan_off.o" -o "/mayhem/fuzz_$name-standalone"
}
build_harness http_parse http
build_harness lz_decompress lz
build_harness tar tar "$OBJ/tar_mock.o"
# net: several parser objects; the libFuzzer binary links the SanCov set, the reproducer the plain set.
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -include sync.h $LIB_FUZZING_ENGINE "$SRC/mayhem/fuzz_net.c" $NETOBJS "$OBJ/net_mock.o" "$OBJ/lsan_off.o" -o /mayhem/fuzz_net
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $INC -include sync.h "$SRC/mayhem/fuzz_net.c" "$OBJ/standalone_main.o" $NETPLAIN "$OBJ/net_mock.o" "$OBJ/lsan_off.o" -o /mayhem/fuzz_net-standalone

# 3) Functional suite with NORMAL flags (no sanitizers), run by mayhem/test.sh.
$CC -O1 -g $COVERAGE_FLAGS $INC "$SRC/mayhem/selftest.c" "$SRC/lib/http.c" "$SRC/lib/lz.c" "$SRC/lib/tar.c" "$SRC/mayhem/tar_mock.c" -o /mayhem/retros_selftest
