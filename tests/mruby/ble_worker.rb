sleep_ms(1) until $ble_worker_start
BLE.advertise(name: "worker")
BLE.value = "worker"
$ble_worker_active = true
sleep_ms(1) until $ble_worker_finish
