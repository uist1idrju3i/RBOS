import unittest

import test_temperature


class ClockTests(unittest.TestCase):
    compile_and_run = test_temperature.TemperatureTests.compile_and_run

    def test_unsupported_clock_rejects_both_units(self):
        headers = {"mrubyc.h": r"""
#ifndef FAKE_MRUBYC_H
#define FAKE_MRUBYC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef int32_t mrbc_int_t;
typedef int mrbc_vtype;
typedef double mrbc_float_t;
enum { MRBC_TT_CLASS, MRBC_TT_INTEGER, MRBC_TT_FLOAT };
typedef struct { int unused; } mrbc_class;
typedef struct { int tt; union { mrbc_class *cls; mrbc_int_t i; double d; }; } mrbc_value;
typedef struct { const char *error; const char *message; } mrbc_vm;
typedef void (*callback)(mrbc_vm *, mrbc_value *, int);
#define MRBC_CLASS(name) #name
#define MRBC_KW_END() true
#define mrbc_type(value) ((value).tt)
#define mrbc_integer(value) ((value).i)
#if MRBC_USE_FLOAT == 2
#define SET_FLOAT_RETURN(value) (v[0] = (mrbc_value){ .tt = MRBC_TT_FLOAT, .d = value })
#endif
static inline void mrbc_incref(mrbc_value *value) {}
static inline void mrbc_decref(mrbc_value *value) {}
void mrbc_raise(mrbc_vm *, const char *, const char *);
mrbc_class *mrbc_define_class(mrbc_vm *, const char *, mrbc_class *);
void mrbc_define_method(mrbc_vm *, mrbc_class *, const char *, callback);
#endif
"""}
        program = r"""
#include <assert.h>
#include <string.h>
#include "rbos/clock.h"
#include "rbos/native.h"
static mrbc_class clock_class;
static callback methods[2];
static unsigned int reads;

void mrbc_raise(mrbc_vm *vm, const char *error, const char *message)
{
  vm->error = error;
  vm->message = message;
}

mrbc_class *mrbc_define_class(mrbc_vm *vm, const char *name, mrbc_class *parent)
{
  assert(strcmp(name, "Clock") == 0);
  return &clock_class;
}

void mrbc_define_method(mrbc_vm *vm, mrbc_class *cls, const char *name, callback method)
{
  assert(cls == &clock_class);
  if (strcmp(name, "monotonic_ms") == 0) methods[0] = method;
  if (strcmp(name, "monotonic_us") == 0) methods[1] = method;
}

static uint64_t read_clock(void *context)
{
  ++reads;
  return 1500;
}

static void check_unsupported(const struct rbos_backend *backend, const char *message)
{
  rbos_clock_define(backend);
  for (unsigned int i = 0; i < 2; ++i) {
    mrbc_vm vm = {0};
    mrbc_value v[] = {{.tt = MRBC_TT_CLASS, .cls = &clock_class}};
    assert(methods[i]);
    methods[i](&vm, v, 0);
    assert(vm.error && strcmp(vm.error, "NotImplementedError") == 0);
    assert(vm.message && strcmp(vm.message, message) == 0);
    assert(v[0].tt == MRBC_TT_CLASS);
  }
  assert(reads == 0);
}

int main(void)
{
  const struct rbos_backend available = { .monotonic_us = read_clock };
#if MRBC_USE_FLOAT == 2
  const struct rbos_backend unavailable = {0};
  check_unsupported(NULL, "Unsupported operation");
  check_unsupported(&unavailable, "Unsupported operation");
  rbos_clock_define(&available);
  for (unsigned int i = 0; i < 2; ++i) {
    mrbc_vm vm = {0};
    mrbc_value v[] = {{.tt = MRBC_TT_CLASS, .cls = &clock_class}};
    methods[i](&vm, v, 0);
    assert(!vm.error && v[0].tt == MRBC_TT_FLOAT && v[0].d == (i ? 1500 : 1));
  }
  assert(reads == 2);
#else
  check_unsupported(&available, "Clock requires double precision Float");
#endif
}
"""
        for float_mode in (0, 1, 2):
            with self.subTest(float_mode=float_mode):
                self.compile_and_run(headers, program, ["src/rbos/clock_binding.c", "src/rbos/native.c"],
                                     [f"-DMRBC_USE_FLOAT={float_mode}"])
