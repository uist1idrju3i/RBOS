#ifndef RBOS_BUTTON_H
#define RBOS_BUTTON_H
#include "rbos/native.h"
void rbos_button_define(const struct rbos_backend *backend);
void rbos_button_service(void);
void rbos_button_reap(void);
void rbos_gpio_irq_open(mrbc_vm *vm, mrbc_value v[], uint32_t pin,
                       uint32_t edges, uint32_t debounce_ms);
void rbos_gpio_irq_poll(mrbc_vm *vm, mrbc_value v[], int argc);
void rbos_gpio_irq_close(mrbc_vm *vm, mrbc_value v[], int argc);
#endif
