#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 2 ]; then
  echo "Usage: $0 <workspace> <new-build-directory>" >&2
  exit 2
fi
script_dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
repo=$(git -C "$script_dir" rev-parse --show-toplevel)
workspace=$(realpath -e -- "$1")
build=$(realpath -m -- "$2")
for tool in west arm-zephyr-eabi-gcc cmake ninja python3; do
  command -v "$tool" >/dev/null || { echo "Preflight missing tool: $tool" >&2; exit 2; }
done
case "$build/" in
  "$repo/"*|"$workspace/"*) echo 'Preflight build must be outside repo/workspace.' >&2; exit 2 ;;
esac
if [ -e "$build" ]; then
  echo 'Preflight requires a new build directory; existing files are not removed.' >&2
  exit 2
fi
"$script_dir/check-workspace.sh" "$workspace"
cd -- "$workspace"
west build -b bm_nrf54l15dk/nrf54l15/cpuapp/s115_softdevice/mcuboot \
  "$repo/firmware" --sysbuild -d "$build" -- -Dfirmware_RBOS_PREFLIGHT=ON \
  "-DEXTRA_DTC_OVERLAY_FILE=$repo/firmware/boards/gpio-irq.overlay;$repo/firmware/boards/i2c-test.overlay;$repo/firmware/boards/spi-test.overlay" \
  "-DEXTRA_CONF_FILE=$repo/firmware/uart.conf;$repo/firmware/storage.conf;$repo/firmware/system-off.conf;$repo/firmware/nfc.conf;$repo/firmware/ble.conf;$repo/firmware/i2c.conf;$repo/firmware/spi.conf"
grep -q 'preflight_gpiote20' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_uart_irq$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]bm_zms_mount$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_nrf_monotonic_us$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]sys_clock_cycle_get_64$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_nrf_power_enter$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]psa_generate_random$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]cracen_get_random$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]nfc_t2t_payload_set$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]nrfx_nfct_irq_handler$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]nrfx_nfct_workaround_timer_handler$' "$build/firmware/zephyr/zephyr.map"
grep -q 'libnfc_t2t\.a(' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_nrf_ble_add$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_nrf_ble_notify$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]ble_adv_data_update$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_i2c_irq$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]nrfx_twim_xfer$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]rbos_spi_irq$' "$build/firmware/zephyr/zephyr.map"
grep -q '[[:space:]]nrfx_spim_xfer$' "$build/firmware/zephyr/zephyr.map"
echo 'BM preflight: PASS (SDK API, generated DT, resource/IRQ guards, compile/link only; not hardware acceptance)'
