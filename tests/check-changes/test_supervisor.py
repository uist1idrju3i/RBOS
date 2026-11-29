from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]

VM_STUB = """#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct mrbc_vm { uint8_t vm_id; volatile int8_t flag_preemption; } mrbc_vm;
typedef struct { uint8_t state, timeslice; mrbc_vm vm; } mrbc_tcb;
enum { TASKSTATE_RUNNING = 3, TASKSTATE_WAITING = 4 };
static inline mrbc_tcb *mrbc_get_tcb(const mrbc_vm *vm)
{ return (mrbc_tcb *)((const char *)vm - offsetof(mrbc_tcb, vm)); }
void mrbc_tick(void);
"""


class SupervisorTests(unittest.TestCase):
    def test_watchdog_completion_deadline_and_start_failure(self):
        import test_temperature
        test_temperature.TemperatureTests.compile_and_run(self, {
            "mrubyc.h": VM_STUB,
        }, r'''
#include <assert.h>
#include "supervisor.h"
static int64_t now;
static unsigned calls, feeds, elapsed;
static int error;
int64_t k_uptime_get(void) { return now; }
int rbos_wdt_start(void) { return error; }
void rbos_wdt_feed(void) { assert(calls > feeds); ++feeds; }
int __real_mrbc_vm_run(mrbc_vm *vm) { (void)vm; return 0; }
void mrbc_tick(void) {}
void rbos_maintenance(bool idle) {
  (void)idle; ++calls;
  unsigned previous=feeds;
  rbos_supervisor_poll(true);
  assert(feeds==previous);
  now+=elapsed;
}
int main(void) {
  rbos_supervisor_poll(true);
  assert(calls==0 && feeds==0);
  error=-1;
  assert(rbos_supervisor_start()==-1);
  rbos_supervisor_poll(true);
  assert(calls==0 && feeds==0);
  error=0;
  assert(rbos_supervisor_start()==0);
  elapsed=1;
  rbos_supervisor_poll(true);
  assert(calls==1 && feeds==1);
  rbos_supervisor_poll(false);
  assert(calls==1 && feeds==1);
  now=10; elapsed=2000;
  rbos_supervisor_poll(false);
  assert(calls==2 && feeds==1);
  elapsed=0; now+=10;
  rbos_supervisor_poll(true);
  assert(calls==3 && feeds==1);
}
''', ["firmware/src/supervisor.c"], [
            "-I" + str(ROOT / "firmware/src"),
            "-I" + str(ROOT / "tools/mrubyc-wasm/supervisor_include"),
            "-DCONFIG_RBOS_WDT=1", "-DCONFIG_RBOS_WDT_TIMEOUT_MS=2000",
            "-DCONFIG_RBOS_SERVICE_INTERVAL_MS=10"])

    def test_deadline_initialization_and_reentry(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'mrubyc.h').write_text(VM_STUB)
            harness = root / 'test.c'
            harness.write_text('''
#include <assert.h>
#include <stdint.h>
#include "supervisor.h"
static int64_t now;
static unsigned calls, idle_calls, depth, ticks;
int64_t k_uptime_get(void) { return now; }
void mrbc_tick(void) { ++ticks; }
int __real_mrbc_vm_run(mrbc_vm *vm) {
  rbos_supervisor_tick();
  if (vm && vm->vm_id) {
    mrbc_tcb *task = mrbc_get_tcb(vm);
    assert(vm->flag_preemption == 2);
    vm->flag_preemption = 0;
    rbos_supervisor_tick();
    assert(vm->flag_preemption == 1);
    vm->flag_preemption = 0;
    task->state = TASKSTATE_WAITING;
    rbos_supervisor_tick();
    assert(vm->flag_preemption == 0);
  }
  return 7;
}
void rbos_maintenance(bool idle) {
  assert(depth++ == 0);
  ++calls;
  if (idle) ++idle_calls;
  now += 20;
  rbos_supervisor_poll(!idle);
  --depth;
}
int main(void) {
  now = 100;
  assert(__wrap_mrbc_vm_run(0) == 7);
  mrbc_vm library = {0};
  assert(__wrap_mrbc_vm_run(&library) == 7);
  assert(library.flag_preemption == 0);
  mrbc_tcb task = {.state = TASKSTATE_RUNNING, .vm = {.vm_id = 1, .flag_preemption = 2}};
  assert(__wrap_mrbc_vm_run(&task.vm) == 7);
  task.state = TASKSTATE_RUNNING;
  rbos_supervisor_tick();
  assert(task.vm.flag_preemption == 0 && ticks == 6);
  rbos_supervisor_poll(true);
  assert(calls == 0);
  rbos_supervisor_start();
  rbos_supervisor_poll(false);
  assert(calls == 1 && idle_calls == 0);
  now = 109;
  rbos_supervisor_poll(true);
  assert(calls == 1);
  now = 110;
  rbos_supervisor_poll(true);
  assert(calls == 2 && idle_calls == 1);
  now = 1000000;
  rbos_supervisor_poll(false);
  assert(calls == 3);
  now = 1000009;
  rbos_supervisor_poll(false);
  assert(calls == 3);
  now = INT64_C(4294967296);
  rbos_supervisor_poll(false);
  assert(calls == 4 && depth == 0);
  return 0;
}
''')
            binary = root / 'supervisor'
            result = subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                '-DCONFIG_RBOS_SERVICE_INTERVAL_MS=10', '-I' + str(root),
                '-I' + str(ROOT / 'tools/mrubyc-wasm/supervisor_include'),
                '-I' + str(ROOT / 'firmware/src'), '-I' + str(ROOT / 'include'),
                str(harness), str(ROOT / 'firmware/src/supervisor.c'), '-o', str(binary)],
                capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            subprocess.run([str(binary)], check=True, timeout=10)
