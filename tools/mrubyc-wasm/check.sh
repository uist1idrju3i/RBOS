#!/usr/bin/env bash
set -euo pipefail

mode=${1:-}
if [[ $# -gt 1 || ( -n "$mode" && "$mode" != --pool-min ) ]]; then
  echo 'Usage: check.sh [--pool-min]' >&2
  exit 2
fi
started=$SECONDS
root=$(cd "$(dirname "$0")/../.." && pwd)
build="$root/tools/mrubyc-wasm/build"
for tool in git ruby make cc emcc node python3 tar timeout; do
  command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 2; }
done
mkdir -p "$build"
cc -std=c11 -Wall -Wextra -Werror -I"$root/include" \
  "$root/src/rbos/event_queue.c" "$root/tools/mrubyc-wasm/test_event_queue.c" \
  -o "$build/test-event-queue"
timeout 10s "$build/test-event-queue"
mruby="$root/vendor/mruby"
if [[ ! -f "$mruby/mrbgems/mruby-compiler/lib/prism/templates/template.rb" ]]; then
  echo 'Prism sources are missing: run git submodule update --init --recursive --depth 1 vendor/mruby' >&2
  exit 2
fi
sha=$(git -C "$mruby" rev-parse HEAD)
host="$build/mruby-$sha"
if [[ ! -d "$host" ]]; then
  mkdir -p "$host"
  tar -C "$mruby" --exclude=.git -cf - . | tar -C "$host" -xf -
fi
(cd "$host" && MRUBY_CONFIG=build_config/mrbc.rb ruby minirake)
mrbc="$host/build/mrbc/bin/mrbc"
"$mrbc" -Brbos_adc_bytecode -o "$build/adc_bytecode.c" "$root/src/rbos/adc.rb"
"$mrbc" -Brbos_button_bytecode -o "$build/button_bytecode.c" "$root/src/rbos/button.rb"
"$mrbc" -Brbos_uart_bytecode -o "$build/uart_bytecode.c" "$root/src/rbos/uart.rb"
"$mrbc" -Brbos_i2c_bytecode -o "$build/i2c_bytecode.c" "$root/src/rbos/i2c.rb"
"$mrbc" -Brbos_spi_bytecode -o "$build/spi_bytecode.c" "$root/src/rbos/spi.rb"
"$mrbc" -Brbos_adc_lifetime_worker -o "$build/adc_lifetime_worker.c" "$root/tests/mruby/adc_lifetime_worker.rb"
"$mrbc" -Brbos_button_lifetime_worker -o "$build/button_lifetime_worker.c" "$root/tests/mruby/button_lifetime_worker.rb"
"$mrbc" -Brbos_peripherals_fixture -o "$build/peripherals_fixture.c" "$root/firmware/ruby/peripherals.rb"

mkdir -p "$build/mrubyc"
for dir in src support mrblib hal; do
  cp -R "$root/vendor/mrubyc/$dir" "$build/mrubyc/"
done
make -C "$build/mrubyc/mrblib" MRBC="$mrbc" all
make -C "$build/mrubyc/src" autogen
mapfile -t sources < <(find "$build/mrubyc/src" -maxdepth 1 -name '*.c' | sort)
mapfile -t bindings < <(find "$root/src/rbos" -type f -name '*.c' | sort)
emscripten_sources=("${sources[@]}" "$build/mrubyc/hal/emscripten/hal.c")
wasm_flags=(-O1 -Wall -Wextra -Wno-unused-parameter)
build_wasm() {
  local output=$1 object_dir="${1%.js}-mrubyc" source
  local -n vendor_sources=$2 compile_options=$3
  shift 3
  local objects=()
  mkdir -p "$object_dir" || return
  (cd "$object_dir" && emcc "${wasm_flags[@]}" "${compile_options[@]}" \
    -Wno-sign-compare -Wno-unterminated-string-initialization -c "${vendor_sources[@]}") || return
  for source in "${vendor_sources[@]}"; do
    objects+=("$object_dir/${source##*/}")
  done
  emcc "${wasm_flags[@]}" "${compile_options[@]}" "$@" "${objects[@]/%.c/.o}" -o "$output"
}
build_runner() {
  local pool=$1 output=$2
  local compile_flags=(
    -include "$root/tools/mrubyc-wasm/runner_config.h"
    -I"$root/include" -I"$root/tools/mrubyc-wasm"
    -I"$build/mrubyc/src" -I"$build/mrubyc/hal/emscripten"
    -DRBOS_WASM_POOL_SIZE="$pool" -DMAX_VM_COUNT=32
  )
  build_wasm "$output" emscripten_sources compile_flags \
  -sASYNCIFY -sNODERAWFS=1 -sENVIRONMENT=node \
  -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 \
  -sASSERTIONS=1 -sSTACK_OVERFLOW_CHECK=1 -sCHECK_NULL_WRITES=1 \
  -sSTACK_SIZE=1048576 -sASYNCIFY_STACK_SIZE=65536 \
  "$root/tools/mrubyc-wasm/main.c" \
  "$build/adc_bytecode.c" \
  "$build/button_bytecode.c" \
  "$build/uart_bytecode.c" \
  "$build/i2c_bytecode.c" \
  "$build/spi_bytecode.c" \
  "$build/adc_lifetime_worker.c" \
  "$build/button_lifetime_worker.c" \
  "$build/peripherals_fixture.c" \
  "${bindings[@]}" "$root/tools/mrubyc-wasm/backend.c" \
  "$root/tools/mrubyc-wasm/native_fixture.c"
}
build_runner 1048576 "$build/runner.js"

for source in "$root"/tests/mruby/*.rb; do
  "$mrbc" -o "$build/$(basename "${source%.rb}").mrb" "$source"
done
for source in "$root"/firmware/ruby/selftest/*.rb; do
  "$mrbc" -o "$build/p1-$(basename "${source%.rb}").mrb" "$source"
done

if [[ "$mode" == --pool-min ]]; then
  mkdir -p "$build/pool-min"
  pool_trial() {
    local kib=$1 runner="$build/runner.js" status=0 log="$build/pool-min/run-$1.log"
    if [[ "$kib" != 1024 ]]; then
      runner="$build/pool-min/runner.js"
      if ! build_runner "$((kib * 1024))" "$runner" > "$build/pool-min/build-$kib.log" 2>&1; then
        cat "$build/pool-min/build-$kib.log"
        exit 1
      fi
    fi
    timeout 30s node "$runner" "$build/p1-coordinator.mrb" \
      "$build/p1-worker_a.mrb" "$build/p1-worker_b.mrb" > "$log" 2>&1 || status=$?
    if [[ "$status" == 0 ]] && grep -Fxq 'PASS: P1 selftest' "$log" && ! grep -Fq 'FAIL:' "$log"; then
      echo "POOL: $kib KiB PASS"
      return 0
    fi
    if [[ "$status" != 0 && "$status" != 124 && "$status" != 137 ]] &&
       grep -Fxq 'Fatal error: Out of memory.' "$log" && ! grep -Fq 'FAIL:' "$log"; then
      echo "POOL: $kib KiB OOM (exit $status)"
      return 1
    fi
    cat "$log"
    echo "Unexpected pool trial failure: $kib KiB / exit $status" >&2
    exit 1
  }
  pool_trial 1024 || { echo 'P1 baseline failed' >&2; exit 1; }
  low=0 high=1024
  while (( high - low > 1 )); do
    mid=$(((low + high) / 2))
    if pool_trial "$mid"; then high=$mid; else low=$mid; fi
  done
  echo "PASS: P1 selftest minimum pool=$high KiB ($((high * 1024)) bytes), lower neighbor=$low KiB"
  echo "POOL: total elapsed=$((SECONDS - started)) s (includes build; user tasks only)"
  exit 0
fi

timeout 30s node "$build/runner.js" "$build/scheduler.mrb" \
  "$build/worker_a.mrb" "$build/worker_b.mrb" "$build/empty.mrb"
echo 'PASS: multiple tasks and empty Ruby program'

timeout 30s node "$build/runner.js" "$build/p1-coordinator.mrb" \
  "$build/p1-worker_a.mrb" "$build/p1-worker_b.mrb" | tee "$build/p1-selftest.log"
grep -Fxq 'PASS: P1 selftest' "$build/p1-selftest.log"
echo 'PASS: ran user-only P1 selftests'

for fixture in spin sleep error empty; do
  "$mrbc" -B"c_${fixture}_code" -o "$build/c_${fixture}_code.c" \
    "$root/research/implementation/a2-p3-evidence/c_${fixture}.rb"
done
supervisor_compile_flags=(
  -finstrument-functions
  -include "$root/research/implementation/a2-p3-evidence/c_system_config.h"
  -DCONFIG_RBOS_SERVICE_INTERVAL_MS=10 -DMAX_VM_COUNT=32
  -DCONFIG_RBOS_WDT=1 -DCONFIG_RBOS_WDT_TIMEOUT_MS=2000
  -I"$root/tools/mrubyc-wasm/supervisor_include" -I"$root/firmware/src"
  -I"$root/include" -I"$root/research/implementation/a2-p3-evidence"
  -I"$build" -I"$build/mrubyc/src"
)
for variant in wrapped control; do
  compile_flags=("${supervisor_compile_flags[@]}")
  supervisor_flags=('-Wl,--wrap=mrbc_vm_run')
  if [[ "$variant" == control ]]; then
    compile_flags+=(-DRBOS_SUPERVISOR_CONTROL)
    supervisor_flags=()
  fi
  build_wasm "$build/supervisor-$variant.js" sources compile_flags \
    -sSINGLE_FILE=1 -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sASSERTIONS=1 \
    -sSTACK_OVERFLOW_CHECK=1 -sSTACK_SIZE=1048576 "${supervisor_flags[@]}" \
    "$root/tools/mrubyc-wasm/test_supervisor.c" "$root/firmware/src/supervisor.c" \
    "$root/tools/mrubyc-wasm/watchdog.c"
  timeout 15s node "$build/supervisor-$variant.js" spin
done
for fixture in empty error sleep stall start-error; do
  timeout 15s node "$build/supervisor-wrapped.js" "$fixture"
done

"$mrbc" -Bmanagement_boundary -o "$build/management_boundary.c" "$root/tests/mruby/management_boundary.rb"
compile_flags=("${supervisor_compile_flags[@]}" -DRBOS_BOUNDARY_TEST -Dhal_abort=mrbc_hal_abort
  -I"$build/mrubyc/hal/emscripten")
build_wasm "$build/supervisor-boundary.js" sources compile_flags \
  -sSINGLE_FILE=1 -sENVIRONMENT=node -sEXIT_RUNTIME=1 \
  -sASSERTIONS=1 -sSTACK_OVERFLOW_CHECK=1 -sSTACK_SIZE=1048576 -Wl,--wrap=mrbc_vm_run \
  "$root/tools/mrubyc-wasm/test_supervisor.c" "$root/firmware/src/supervisor.c" \
  "$root/tools/mrubyc-wasm/watchdog.c" "$root/tools/mrubyc-wasm/backend.c" \
  "$build/adc_bytecode.c" "$build/button_bytecode.c" "$build/uart_bytecode.c" "$build/i2c_bytecode.c" "$build/spi_bytecode.c" "${bindings[@]}"
timeout 30s node "$build/supervisor-boundary.js" boundary

oom_sources=()
for source in "${emscripten_sources[@]}"; do
  case "$source" in */alloc.c) ;; *) oom_sources+=("$source") ;; esac
done
oom_bindings=()
for source in "${bindings[@]}"; do
  case "$source" in */adc_binding.c|*/gpio_binding.c|*/button.c) ;; *) oom_bindings+=("$source") ;; esac
done
runner_compile_flags=(
  -include "$root/tools/mrubyc-wasm/runner_config.h" -DMAX_VM_COUNT=32
  -I"$build/mrubyc/src" -I"$build/mrubyc/hal/emscripten"
)
compile_flags=("${runner_compile_flags[@]}" -I"$root/include")
build_wasm "$build/binding-oom.js" oom_sources compile_flags \
  -sASYNCIFY -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sASSERTIONS=1 -sCHECK_NULL_WRITES=1 -sSTACK_SIZE=1048576 \
  "$root/tools/mrubyc-wasm/test_binding_oom.c" "${oom_bindings[@]}" \
  "$build/adc_bytecode.c" "$build/button_bytecode.c" "$build/uart_bytecode.c" "$build/i2c_bytecode.c" "$build/spi_bytecode.c"
python3 "$root/tools/mrubyc-wasm/check-allocations.py" "$build"
timeout 15s node "$build/binding-oom.js" rng-failure 0

for profile in stress fault; do
  for source in "$root"/firmware/ruby/"$profile"/*.rb; do
    "$mrbc" -o "$build/p1-$profile-$(basename "${source%.rb}").mrb" "$source"
  done
done
echo 'PASS: compiled stress spinners and OOM fault task (compile only)'

for fixture in empty bytecode_mutation bytecode_lifetime bytecode_lifetime_consumer; do
  symbol="${fixture#bytecode_}"
  "$mrbc" "-Bbytecode_$symbol" -o "$build/bytecode_$symbol.c" "$root/tests/mruby/$fixture.rb"
done
python3 - "$build" <<'PY'
from pathlib import Path
import re
import sys
build = Path(sys.argv[1])
source = (build / 'bytecode_empty.c').read_text()
for name, index in [('wrong_magic', 0), ('wrong_version', 4)]:
    tokens = list(re.finditer(r'0x[0-9a-fA-F]{2}', source))
    token = tokens[index]
    changed = source[:token.start()] + '0x00' + source[token.end():]
    (build / f'bytecode_{name}.c').write_text(changed.replace('bytecode_empty', f'bytecode_{name}'))
PY
compile_flags=("${runner_compile_flags[@]}" -I"$build")
build_wasm "$build/test-bytecode.js" emscripten_sources compile_flags \
  -sASYNCIFY -sENVIRONMENT=node -sEXIT_RUNTIME=1 \
  -sASSERTIONS=1 -sSTACK_OVERFLOW_CHECK=1 -sCHECK_NULL_WRITES=1 \
  -sSTACK_SIZE=1048576 -sASYNCIFY_STACK_SIZE=65536 \
  "$root/tools/mrubyc-wasm/test_bytecode.c"
timeout 30s node "$build/test-bytecode.js" | tee "$build/bytecode.log"
ram_sources=()
for source in "${emscripten_sources[@]}"; do
  case "$source" in */alloc.c|*/symbol.c) ;; *) ram_sources+=("$source") ;; esac
done
build_wasm "$build/test-ram.js" ram_sources compile_flags \
  -sASYNCIFY -sENVIRONMENT=node -sEXIT_RUNTIME=1 \
  -sASSERTIONS=1 -sSTACK_SIZE=1048576 \
  "$root/tools/mrubyc-wasm/test_ram.c"
for fixture in empty button; do
  timeout 30s node "$build/test-ram.js" "$fixture" | tee "$build/ram-$fixture.log"
  grep -Fxq 'PASS: Wasm RAM stages and accounting' "$build/ram-$fixture.log"
  for stage in init tcb load begin string_new string_changed; do
    grep -q "^RAM: Wasm stage=$stage .* fixture=$fixture$" "$build/ram-$fixture.log"
  done
done
if timeout 30s node "$build/test-ram.js" invalid >"$build/ram-invalid.log" 2>&1; then
  ram_status=0
else
  ram_status=$?
fi
if [[ "$ram_status" != 1 ]] || ! grep -Fxq 'FAIL: RAM accounting' "$build/ram-invalid.log"; then
  cat "$build/ram-invalid.log" >&2
  exit 1
fi
echo 'PASS: Wasm RAM invalid fixture rejected'
for marker in \
  'const empty Ruby accepted' 'bytecode String changed' \
  'bytecode rescue executed' 'bytecode ensure executed' \
  'const nonempty catch table inside blob' \
  'const blob unchanged after String mutation' 'bytecode lifetime producer' \
  'bytecode lifetime consumer' 'const symbol and method retained after producer deletion' \
  'const bad magic task rejected' 'const bad version task rejected' \
  'task creation refused on VM ID exhaustion'; do
  grep -Fxq "PASS: $marker" "$build/bytecode.log"
done

mutex_case() {
  local expected=$1 log="$build/mutex-$1.log"
  shift
  timeout 30s node "$build/runner.js" "$@" | tee "$log"
  if grep -Fq 'FAIL:' "$log" || ! grep -Fxq "PASS: $expected" "$log"; then
    echo "Missing mutex PASS or unexpected FAIL: $expected" >&2
    exit 1
  fi
}
mutex_case 'mutex owner termination' "$build/mutex_terminated.mrb" \
  "$build/mutex_fault_owner.mrb" "$build/mutex_fault_waiter.mrb"
mutex_case 'mutex ensure release' "$build/mutex_ensure.mrb" \
  "$build/mutex_fault_owner.mrb" "$build/mutex_fault_waiter.mrb"
mutex_case 'mutex priority inversion' "$build/mutex_inversion.mrb" \
  "$build/mutex_fault_owner.mrb" "$build/mutex_fault_middle.mrb" "$build/mutex_fault_waiter.mrb"

for fixture in ret_blk_ensure nested_rescue_ensure; do
  timeout 30s node "$build/runner.js" "$build/$fixture.mrb" 2>&1 | tee "$build/$fixture.log"
  grep -Fxq "PASS: bytecode compatibility $fixture" "$build/$fixture.log"
done

python3 "$root/tools/mrubyc-wasm/check-contracts.py" --run "$build"

expect_failure() {
  local expected=$1 marker=$2 status=0
  shift 2
  timeout 30s node "$build/runner.js" "$@" > "$build/expected-failure.log" 2>&1 || status=$?
  if [[ "$status" != "$expected" ]] || ! grep -Fq "$marker" "$build/expected-failure.log"; then
    cat "$build/expected-failure.log"
    echo "Unexpected failure result: $status (expected $expected / $marker)" >&2
    exit 1
  fi
  cat "$build/expected-failure.log"
  echo "PASS: expected failure detected (exit $status / $marker)"
}
expect_failure 1 'Assertion failed: vm->ret_blk == 0,' \
  "$build/ret_blk_ensure_adc_override.mrb" "$build/peripherals.mrb"
expect_failure 1 'P1 selftest: same-priority fairness' "$build/p1-coordinator.mrb" \
  "$build/fairness_unfair_worker.mrb" "$build/p1-worker_b.mrb"
expect_failure 1 'expected smoke failure' "$build/expected_failure.mrb" "$build/empty.mrb"
expect_failure 1 'Mutex unlock error. not owner or not locked.' \
  "$build/mutex_non_owner.mrb" "$build/mutex_fault_owner.mrb"
if grep -Fq 'FAIL:' "$build/expected-failure.log" ||
   ! grep -Fxq 'PASS: non-owner unlock ready' "$build/expected-failure.log"; then
  echo 'Missing non-owner assertion setup PASS or unexpected FAIL' >&2
  exit 1
fi
echo 'PASS: mutex non-owner unlock assertion'
expect_failure 1 'Unimplemented opcode (0x61) found (Exception)' "$build/idiom_avoid_lambda.mrb"
expect_failure 1 'no block given (yield)' "$build/idiom_avoid_symbol_proc.mrb"
expect_failure 2 'Unsupported int64 (set MRBC_INT64 in vm_config)' "$build/idiom_avoid_int64.mrb"
expect_failure 2 'Usage:'
expect_failure 2 'Cannot open bytecode:' "$build/missing.mrb"
expect_failure 2 'Invalid bytecode size:' "$root/tests/mruby/empty.rb"
expect_failure 1 'Fatal error: Out of memory.' "$build/p1-fault-oom.mrb"
python3 - "$build/empty.mrb" "$build/wrong-version.mrb" <<'PY'
from pathlib import Path
import sys
data = bytearray(Path(sys.argv[1]).read_bytes())
data[4:8] = b'0000'
Path(sys.argv[2]).write_bytes(data)
data[:4] = b'NOPE'
Path(sys.argv[2]).with_name('wrong-magic.mrb').write_bytes(data)
data[:8] = b'RITE0400'
data[8:12] = (len(data) + 1).to_bytes(4, 'big')
Path(sys.argv[2]).with_name('wrong-size.mrb').write_bytes(data)
PY
expect_failure 2 'Failed to load bytecode:' "$build/wrong-version.mrb"
expect_failure 2 'Invalid bytecode header:' "$build/wrong-magic.mrb"
expect_failure 2 'Invalid declared bytecode size:' "$build/wrong-size.mrb"

count=0
if [[ -d "$root/src" ]]; then
  while IFS= read -r -d '' source; do
    "$mrbc" -o "$build/src-$count.mrb" "$source"
    count=$((count + 1))
  done < <(find "$root/src" -type f -name '*.rb' -print0)
fi
echo "PASS: compiled $count src Ruby files (zero is allowed)"
